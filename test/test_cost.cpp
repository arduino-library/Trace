/*
 * Number of EEPROM bytes written per message. A byte takes 3.4 ms on the ATmega328P, during
 * which the program waits: this is nearly the whole execution time of log ().
 */

#ifndef ARDUINO

#include "test.h"
#include "helpers.h"


// Bytes written by one log () call
static long cost (Device &d, uint16_t value) {
  long before = EEPROM.writes;
  d.trace.log (1, value);
  return EEPROM.writes - before;
}


// Fill the buffer of 100 entries with one message per second and no wrap-around at the end
static void fill (Device &d) {
  d.run (256000);
  for (int i = 0; i < 100; i++) { d.trace.log (1, 0x0101); d.run (1000); }
}


// Full buffer: timestamp, value (2 bytes) and index, the message code is unchanged
TEST (cost_message) {
  eraseEeprom ();
  Device d (TRACE_1S, 100);
  fill (d);
  CHECK_EQ (cost (d, 0x0202), 4);
  d.run (1000);
  CHECK_EQ (cost (d, 0x0303), 4);
}


// The same with a service entry before the message: message code and value (2 bytes)
TEST (cost_message_after_wrap_around) {
  eraseEeprom ();
  Device d (TRACE_1S, 100);
  fill (d);
  cost (d, 0x0202);                       // overwrites the first service entry
  d.run (256000);
  CHECK_EQ (cost (d, 0x0303), 4 + 3);
  d.run (1000);
  CHECK_EQ (cost (d, 0x0404), 4);         // only once
}

#endif // ARDUINO
