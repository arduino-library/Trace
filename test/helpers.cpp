/*
 * Helpers for the Trace tests, see helpers.h
 */

#ifndef ARDUINO

#include <cstring>
#include "helpers.h"

uint32_t   stubMillis;
SerialStub Serial;
EepromStub EEPROM;

const char *msgList[] = { "Power on", "Event %u" };
const size_t MSG_LIST_SIZE = sizeof msgList / sizeof msgList[0];


/*
 * Erase the EEPROM
 */
void eraseEeprom (void) {
  memset (EEPROM.data, 0xFF, sizeof EEPROM.data);
  EEPROM.writes = 0;
  EEPROM.writesToPowerLoss = -1;
}


/*
 * Output of dump ()
 */
std::string dump (TraceClass &trace) {
  Serial.out.clear ();
  trace.dump ();
  return Serial.out;
}


/*
 * Expected time column, computed from the time in ms
 */
std::string timeStr (uint64_t ms, uint32_t period) {
  ms = ms / period * period;
  uint64_t s = ms / 1000;
  char buf[64];
  int n = snprintf (buf, sizeof buf, "%3ud %02u:%02u", (unsigned)(s / 86400), (unsigned)(s / 3600 % 24), (unsigned)(s / 60 % 60));
  if (period < 60000) n += snprintf (buf + n, sizeof buf - n, ":%02u", (unsigned)(s % 60));
  if (period < 1000)  n += snprintf (buf + n, sizeof buf - n, ".%u", (unsigned)(ms % 1000 / 100));
  return std::string (buf) + "  ";
}


/*
 * Expected line of an event
 */
std::string eventStr (uint64_t ms, uint32_t period, unsigned value) {
  return timeStr (ms, period) + "Event " + std::to_string (value) + "\n";
}


/*
 * Power-up
 */
Device::Device (TracePeriod_e period, uint16_t bufSize, const char **list) : ms (0) {
  stubMillis = 0;
  trace.initialize (ADDR, bufSize, period, list, list ? MSG_LIST_SIZE : 0);
}


/*
 * Let the time pass
 */
void Device::run (uint64_t duration) {
  ms += duration;
  while (duration) {
    uint32_t step = duration > 1000000 ? 1000000 : (uint32_t)duration;
    stubMillis += step;
    duration   -= step;
    trace.loopHandler ();
  }
}

#endif // ARDUINO
