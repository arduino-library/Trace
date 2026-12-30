/*
 * Host replacement for the parts of the Arduino core used by the Trace library:
 * a clock that the test sets, and a serial port that collects the output in a string
 */

#ifndef __STUB_ARDUINO_H
#define __STUB_ARDUINO_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string>

#define F(x) x
#define DEC  10

extern uint32_t stubMillis;
inline uint32_t millis (void) { return stubMillis; }

struct SerialStub {
  std::string out;
  void print   (const char *s) { out += s; }
  void print   (char c)        { out += c; }
  void print   (long v, int)   { out += std::to_string (v); }
  void println (const char *s) { out += s; out += "\n"; }
  void println (long v, int)   { out += std::to_string (v) + "\n"; }
  void println (void)          { out += "\n"; }
};
extern SerialStub Serial;

#endif // __STUB_ARDUINO_H
