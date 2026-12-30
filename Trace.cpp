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




void TraceClass::initialize (uint16_t eepromAddr, uint16_t bufSize, TracePeriod_t period, const char **msgList, const size_t msgListSize, void(*callback)(void)) {

  assert (eepromAddr + sizeof(this->index) + sizeof(TraceMsg_t) * bufSize <= EEPROM.length());

  this->eepromAddr  = eepromAddr;
  this->bufSize     = bufSize;
  this->periodMs    = period;
  this->msgList     = msgList;
  this->msgListSize = msgListSize;
  this->callback    = callback;

  // Read the index from EEPROM
  eepromRead (eepromAddr, (uint8_t*)&this->index, sizeof(this->index));

  if (this->index >= bufSize) this->index = 0;

}


void TraceClass::loopHandler (void) {

  if (!active) return;

  while (millis () - stampTs >= periodMs) {
    stamp++;
    if (stamp == 0) wraps++;
    stampTs += periodMs;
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
  loggedWraps = 0xFFFF;
  stop ();
}


void TraceClass::log (char message, uint16_t value) {
  if (!active) return;
  if (bufSize == 0) return;

  // Service entry, only if the wrap-around count is new for the reader of the trace buffer
  if (wraps != loggedWraps) {
    writeEntry (TRACE_MSG_WRAP, wraps);
    loggedWraps = wraps;
  }

  writeEntry (message, value);
}


/*
 * Append an entry to the circular buffer
 */
void TraceClass::writeEntry (char message, uint16_t value) {
  TraceMsg_t msg;

  msg.stamp   = stamp;
  msg.message = message;
  msg.value   = value;

  // Save the trace message to EEPROM
  eepromWrite (eepromAddr + sizeof(index) + index * sizeof(TraceMsg_t), (uint8_t *)&msg, sizeof(TraceMsg_t));

  index++;
  if (index >= bufSize) index = 0;

  // Save the index to EEPROM
  eepromWrite (eepromAddr, (uint8_t*)&index, sizeof(index));
}



void TraceClass::dump (void) {
  uint16_t i, idx;
  uint16_t msgWraps = 0;      // Wrap-around count that applies to the current message
  bool     valid    = false;  // msgWraps is known
  TraceMsg_t msg;

  if (bufSize == 0) return;

  // The oldest entry is the next one to be overwritten
  idx = index;

  for (i = 0; i < bufSize; i++) {
    // Read the trace message from EEPROM
    eepromRead (eepromAddr + sizeof(index) + idx * sizeof(TraceMsg_t), (uint8_t *)&msg, sizeof(TraceMsg_t));

    if (msg.message == TRACE_MSG_WRAP) {
      msgWraps = msg.value;
      valid    = true;
    }
    else if (msg.message == TRACE_MSG_EMPTY) {
      // Never written
    }
    else if (msgList == nullptr) {
      printTime (msgWraps, msg.stamp, valid);
      Serial.print   (msg.message);
      Serial.print   (' ');
      Serial.println (msg.value, DEC);
    }
    else if ((size_t)msg.message < msgListSize) {
      printTime (msgWraps, msg.stamp, valid);
      snprintf(printBuffer, sizeof(printBuffer), msgList[(size_t)msg.message], msg.value);
      Serial.println (printBuffer);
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
 * resolution, seconds and tenths of a second. Prints dashes if it is not valid.
 */
void TraceClass::printTime (uint16_t wraps, uint8_t stamp, bool valid) {
  uint32_t ticks = ((uint32_t)wraps << 8) | stamp;
  uint32_t sec;
  uint8_t  tenths = 0;

  if (periodMs < 1000) {
    sec    = ticks / (1000 / periodMs);
    tenths = ticks % (1000 / periodMs) * periodMs / 100;
  }
  else {
    sec = ticks * (periodMs / 1000);
  }

  if (valid) {
    snprintf (printBuffer, sizeof(printBuffer), "%3ud %02u:%02u", (uint16_t)(sec / 86400),
              (uint16_t)(sec / 3600 % 24), (uint16_t)(sec / 60 % 60));
    Serial.print (printBuffer);
  }
  else {
    Serial.print (F("  -d --:--"));
  }

  if (periodMs < TRACE_1MIN) {
    if (valid) {
      snprintf (printBuffer, sizeof(printBuffer), ":%02u", (uint16_t)(sec % 60));
      Serial.print (printBuffer);
    }
    else {
      Serial.print (F(":--"));
    }
  }

  if (periodMs < 1000) {
    Serial.print ('.');
    if (valid) Serial.print (tenths, DEC);
    else       Serial.print ('-');
  }

  Serial.print (F("  "));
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


