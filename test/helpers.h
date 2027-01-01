/*
 * Helpers for the Trace tests: erased EEPROM, simulated time, dump to a string and an
 * independent implementation of the time format
 */

#ifndef __HELPERS_H
#define __HELPERS_H

#include <string>
#include "Arduino.h"
#include "EEPROM.h"
#include "Trace.h"

static const uint16_t ADDR = 64;     // trace start address in EEPROM
static const uint64_t DAY  = 86400000;

extern const char *msgList[];        // 0: "Power on", 1: "Event %u"
extern const size_t MSG_LIST_SIZE;

void        eraseEeprom (void);                       // all 0xFF, write counter 0
std::string dump (TraceClass &trace);                 // output of dump ()
std::string timeStr (uint64_t ms, uint32_t period);   // expected time column of a message
std::string eventStr (uint64_t ms, uint32_t period, unsigned value);  // expected line of "Event <value>"


/*
 * A powered-up device: a new object with the clock at 0, the EEPROM is kept
 */
struct Device {
  TraceClass trace;
  uint64_t   ms;                     // time since power-up or reset
  Device (TracePeriod_e period, uint16_t bufSize = 200, const char **list = msgList);
  void run (uint64_t ms);            // time passes, with a loop pass at least every 1000 s
  void log (char message, uint16_t value = 0) { trace.log (TRACE_INFO, message, value); }
};

#endif // __HELPERS_H
