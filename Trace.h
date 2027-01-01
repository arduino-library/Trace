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


#ifndef __TRACE_H
#define __TRACE_H

#include <Arduino.h>

#define TRACE_PRINTF_BUF_SIZE  40   // Character buffer size for intermediate print formatting

/*
 * Trace message layout
 */
struct TraceMsg_t {
  uint8_t  stamp;    // Timestamp, wraps around after 256 periods
  char     message;
  uint16_t value;
};


/*
 * Reserved message codes, not to be used by the application
 */
#define TRACE_MSG_WRAP   ((char)0xFE)  // Service entry: the value is the wrap-around count of the timestamp
#define TRACE_MSG_EMPTY  ((char)0xFF)  // Erased EEPROM


/*
 * Reserved wrap-around count: no count available, same as an erased EEPROM
 */
#define TRACE_WRAPS_NONE  0xFFFF


/*
 * Timestamp resolution, the values are the period in ms
 * The timestamp and its 16 bit wrap-around count limit the time range
 */
enum TracePeriod_t : uint32_t {
  TRACE_100MS = 100,    // Range:  19 days,  printed as 0d 00:00:00.0
  TRACE_1S    = 1000,   // Range: 194 days,  printed as 0d 00:00:00
  TRACE_10S   = 10000,  // Range:   5 years, printed as 0d 00:00:00
  TRACE_1MIN  = 60000   // Range:  32 years, printed as 0d 00:00
};



/*
 * Trace class definition
 */
class TraceClass {

  public:
    /*
     * Initialize the trace object
     * Prerequisite: Serial.begin() must be called first
     * Parameters:
     *   eepromAddr  : start address in EEPROM
     *   bufSize     : trace buffer size in messages, occupies 4 * bufSize + 4 bytes in EEPROM
     *   period      : timestamp resolution, also selects the printed time format
     *   msgList     : trace message string lookup table
     *   msgListSize : size of the trace message string lookup table
     *   callback    : optional callback function for executing time critical tasks during trace dump
     */
    void initialize (
        uint16_t eepromAddr,
        uint16_t bufSize,
        TracePeriod_t period,
        const char **msgList = nullptr,
        const size_t msgListSize = 0,
        void(*callback)(void) = nullptr
        );


    /*
     * Initialize the trace object, with the trace message strings in flash
     * Parameters, if different from above:
     *   msgText : function that returns the string of a trace message: F("..."),
     *             or nullptr if there is no such message, which is then not printed
     */
    void initialize (
        uint16_t eepromAddr,
        uint16_t bufSize,
        TracePeriod_t period,
        const __FlashStringHelper *(*msgText)(uint8_t message),
        void(*callback)(void) = nullptr
        );


    /*
     * Call this function in the Arduino main loop
     */
    void loopHandler (void);


    /*
     * Start incrementing the timestamp
     */
    void start (void);


    /*
     * Stop incrementing the timestamp
     */
    void stop (void);


    /*
     * Reset the timestamp, also stops incrementing
     */
    void reset (void);


    /*
     * Write a new trace message to EEPROM
     * If the timestamp has wrapped around since the previous message, or if this is the
     * first message after a power-up or a reset, then a service entry with the
     * wrap-around count is written first. Nothing is written without a message.
     * Parameters:
     *   message : user-readable ascii character identifying the trace message
     *   value   : integer value
     */
    void log (char message, uint16_t value = 0);

    /*
     * Dump the accumulated trace buffer
     * Every message is printed with the time since power-up or since the last reset,
     * followed by the current time. For messages written by an older version of the library
     * only the time since the last wrap-around is known: the days are printed as a dash.
     * Parameters:
     *   maxMessages : print only this number of the latest messages, default: all
     */
     void dump (uint16_t maxMessages = 0xFFFF);



  private:
    void writeEntry (char message, uint16_t value);
    bool readEntry (uint16_t idx, TraceMsg_t *msg);
    void printTime (uint16_t wraps, uint8_t stamp, bool wrapsKnown);
    void print2Digits (char prefix, uint8_t value);
    void eepromWrite (uint16_t addr, uint8_t *buf, uint16_t bufSize);
    void eepromRead (uint16_t addr, uint8_t *buf, uint16_t bufSize);
    const char **msgList  = nullptr;
    const __FlashStringHelper *(*msgText)(uint8_t) = nullptr;
    void(*callback)(void) = nullptr;
    uint32_t periodMs    = TRACE_1S;
    uint32_t stampTs     = 0;
    uint32_t printDelay  = 0;
    uint16_t eepromAddr  = 0;
    uint16_t bufSize     = 0;
    uint16_t index       = 0;
    size_t msgListSize   = 0;
    uint16_t wraps       = 0;      // Wrap-around count of the timestamp
    uint16_t loggedWraps = TRACE_WRAPS_NONE;  // Wrap-around count of the last service entry since power-up or reset
    uint8_t  stamp       = 0;
    bool     active      = true;
    char printBuffer[TRACE_PRINTF_BUF_SIZE];
};







#endif // __TRACE_H
