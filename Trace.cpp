/*
 * Trace Buffer Implementation
 *
 * This source file can be found under:
 * http://www.github.com/arduino-library/Trace
 *
 * Please visit:
 *   http://www.microfarad.de
 *   http://www.github.com/microfarad-de
 *   http://www.github.com/arduino-library
 *
 * Copyright (C) 2025 Karim Hraibi (khraibi at gmail.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "Trace.h"
#include <EEPROM.h>
#include <assert.h>


TraceClass Trace;



void TraceClass::initialize (uint16_t eepromAddr, uint16_t bufSize, TracePeriod_e period, const char **msgList, const size_t msgListSize, void(*callback)(void)) {

  // The trace data must fit into the EEPROM. It occupies 4 * bufSize + 5 bytes from eepromAddr on:
  //   buffer index                               : 2 bytes
  //   messages                                   : 4 bytes each, bufSize messages
  //   wrap-around count of the oldest messages   : 2 bytes
  //   trace level                                : 1 byte
  assert (eepromAddr + sizeof(this->index) + sizeof(TraceMsg_t) * bufSize + sizeof(uint16_t) + sizeof(this->level) <= EEPROM.length());

  this->eepromAddr  = eepromAddr;
  this->bufSize     = bufSize;
  this->periodMs    = period;
  this->msgList     = msgList;
  this->msgListSize = msgListSize;
  this->msgText     = nullptr;
  this->callback    = callback;

  // Read the index from EEPROM
  eepromRead (eepromAddr, (uint8_t*)&this->index, sizeof(this->index));

  if (this->index >= bufSize) this->index = 0;

  // Read the trace level from EEPROM
  eepromRead (levelAddr (), &this->level, sizeof(this->level));

  if (this->level > TRACE_LEVEL_MAX) this->level = TRACE_LEVEL_DEFAULT;

}


void TraceClass::initialize (uint16_t eepromAddr, uint16_t bufSize, TracePeriod_e period, const __FlashStringHelper *(*msgText)(uint8_t), void(*callback)(void)) {
  initialize (eepromAddr, bufSize, period, nullptr, 0, callback);
  this->msgText = msgText;
}


void TraceClass::loopHandler (void) {
  uint32_t elapsed, ticks;

  if (!active) return;

  elapsed = millis () - stampTs;
  if (elapsed >= periodMs) {
    ticks    = elapsed / periodMs;  // More than one if the main loop was blocked
    stampTs += ticks * periodMs;
    ticks   += stamp;
    stamp    = ticks;
    wraps   += ticks >> 8;
  }
}


void TraceClass::start (void) {
  if (active) return;
  stampTs = millis ();
  active = true;
}


void TraceClass::stop (void) {
  active = false;
}


void TraceClass::reset (void) {
  stamp       = 0;
  wraps       = 0;
  loggedWraps = TRACE_WRAPS_NONE;
  stop ();
}


void TraceClass::log (TraceLevel_e level, char message, uint16_t value) {
  if (level > this->level) return;
  if (!active) return;
  if (bufSize == 0) return;

  // Service entry, only if the wrap-around count is new for the reader of the trace buffer
  if (wraps != loggedWraps) {
    writeEntry (TRACE_MSG_WRAP, wraps);
    loggedWraps = wraps;
  }

  writeEntry (message, value);

  // Save the index to EEPROM, only once for both entries
  eepromWrite (eepromAddr, (uint8_t*)&index, sizeof(index));
}


void TraceClass::setLevel (int level) {
  if (level < 0 || level > TRACE_LEVEL_MAX) level = TRACE_LEVEL_DEFAULT;
  this->level = level;
  if (bufSize == 0) return;  // Not initialized: the address is not known
  eepromWrite (levelAddr (), &this->level, sizeof(this->level));
}


// No default label, so that a level without a name is a compiler error (requires -Wall)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wswitch"
const __FlashStringHelper *TraceClass::getLevelText (void) {
  switch ((TraceLevel_e)level) {
    case TRACE_OFF:   return F("OFF");
    case TRACE_ERROR: return F("ERROR");
    case TRACE_INFO:  return F("INFO");
    case TRACE_DEBUG: return F("DEBUG");
  }
  return F("?");
}
#pragma GCC diagnostic pop


/*
 * Append an entry to the circular buffer and advance the index, without saving the index
 */
void TraceClass::writeEntry (char message, uint16_t value) {
  TraceMsg_t msg;
  uint16_t addr = eepromAddr + sizeof(index) + index * sizeof(TraceMsg_t);

  // If a service entry is about to be overwritten, then keep its wrap-around count: it
  // applies to the messages that follow it, which are now the oldest ones
  eepromRead (addr, (uint8_t *)&msg, sizeof(TraceMsg_t));
  if (msg.message == TRACE_MSG_WRAP) {
    eepromWrite (wrapsAddr (), (uint8_t *)&msg.value, sizeof(msg.value));
  }

  // The timestamp of a service entry is not used: keep the old byte, which saves a write access
  if (message != TRACE_MSG_WRAP) msg.stamp = stamp;
  msg.message = message;
  msg.value   = value;

  // Save the trace message to EEPROM
  eepromWrite (addr, (uint8_t *)&msg, sizeof(TraceMsg_t));

  index++;
  if (index >= bufSize) index = 0;
}



/*
 * Read an entry from the circular buffer
 * Returns true if it is a message to be printed
 */
bool TraceClass::readEntry (uint16_t idx, TraceMsg_t *msg) {
  eepromRead (eepromAddr + sizeof(index) + idx * sizeof(TraceMsg_t), (uint8_t *)msg, sizeof(TraceMsg_t));

  if (msg->message == TRACE_MSG_WRAP || msg->message == TRACE_MSG_EMPTY) return false;
  if (msgText != nullptr) return msgText (msg->message) != nullptr;
  return msgList == nullptr || (size_t)msg->message < msgListSize;
}



void TraceClass::dump (uint16_t maxMessages) {
  uint16_t i, idx;
  uint16_t skip = 0;    // Number of the oldest messages that are not printed
  uint16_t msgWraps;    // Wrap-around count that applies to the current message
  bool     wrapsKnown;  // False for messages written by an older version of the library
  TraceMsg_t msg;

  if (bufSize == 0) return;

  for (i = 0; i < bufSize; i++) {
    if (readEntry (i, &msg)) skip++;
  }
  skip = skip > maxMessages ? skip - maxMessages : 0;

  // Wrap-around count of the oldest messages, from their overwritten service entry
  eepromRead (wrapsAddr (), (uint8_t *)&msgWraps, sizeof(msgWraps));
  wrapsKnown = (msgWraps != TRACE_WRAPS_NONE);

  // The oldest entry is the next one to be overwritten
  idx = index;

  for (i = 0; i < bufSize; i++) {
    if (readEntry (idx, &msg)) {
      if (skip > 0) {
        skip--;
      }
      else {
        printTime (msgWraps, msg.stamp, wrapsKnown);
        if (msgText != nullptr) {
          snprintf_P(printBuffer, sizeof(printBuffer), reinterpret_cast<const char *>(msgText (msg.message)), msg.value);
          Serial.println (printBuffer);
        }
        else if (msgList == nullptr) {
          Serial.print   (msg.message);
          Serial.print   (' ');
          Serial.println (msg.value, DEC);
        }
        else {
          snprintf(printBuffer, sizeof(printBuffer), msgList[(size_t)msg.message], msg.value);
          Serial.println (printBuffer);
        }
      }
    }
    else if (msg.message == TRACE_MSG_WRAP) {
      msgWraps   = msg.value;
      wrapsKnown = true;
    }
    idx++;
    if (idx >= bufSize) idx = 0;

    if (callback != nullptr) callback();
  }

  // Current time, catch up with the time spent printing
  loopHandler ();
  printTime (wraps, stamp, true);
  Serial.println (F("now"));
  Serial.println ();
}


/*
 * Print the time of a message as days, hours, minutes and, depending on the
 * resolution, seconds and tenths of a second. If the wrap-around count is not known, then
 * the days are printed as a dash, followed by the time since the last wrap-around.
 */
void TraceClass::printTime (uint16_t wraps, uint8_t stamp, bool wrapsKnown) {
  uint32_t ticks = stamp;
  uint32_t sec;
  uint8_t  tenths = 0;

  if (wrapsKnown) ticks |= (uint32_t)wraps << 8;

  if (periodMs < TRACE_1S) {
    sec    = ticks / (1000 / periodMs);
    tenths = ticks % (1000 / periodMs) * periodMs / 100;
  }
  else {
    sec = ticks * (periodMs / 1000);
  }

  if (wrapsKnown) {
    uint16_t days = sec / 86400;
    if (days < 100) Serial.print (' ');
    if (days < 10)  Serial.print (' ');
    Serial.print (days, DEC);
  }
  else {
    Serial.print (F("  -"));
  }

  Serial.print ('d');
  print2Digits (' ', sec / 3600 % 24);
  print2Digits (':', sec / 60 % 60);
  if (periodMs < TRACE_1MIN) print2Digits (':', sec % 60);

  if (periodMs < TRACE_1S) {
    Serial.print ('.');
    Serial.print (tenths, DEC);
  }

  Serial.print (F("  "));
}


/*
 * Print a prefix character and a value from 0 to 99 with two digits
 */
void TraceClass::print2Digits (char prefix, uint8_t value) {
  Serial.print (prefix);
  Serial.print ((char)('0' + value / 10));
  Serial.print ((char)('0' + value % 10));
}




void TraceClass::eepromWrite (uint16_t addr, uint8_t *buf, uint16_t bufSize) {
  uint8_t i, v;

  for (i = 0; i < bufSize && i < EEPROM.length (); i++) {
    v = EEPROM.read (addr + i);
    if ( buf[i] != v) EEPROM.write (addr + i, buf[i]);
  }
}



void TraceClass::eepromRead (uint16_t addr, uint8_t *buf, uint16_t bufSize) {
  uint8_t i;

  for (i = 0; i < bufSize; i++) {
    buf[i] = EEPROM.read (addr + i);
  }
}


