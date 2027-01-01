/*
 * Host replacement for the parts of the Arduino core used by the Trace library:
 * a clock that the test sets, a serial port that collects the output in a string, and a
 * model of the separate flash memory
 *
 * On the AVR, flash and RAM have separate address spaces. Here a flash address is the
 * normal address with an additional bit set, which makes it invalid: code that reads a
 * flash string like a string in RAM crashes, and the flash functions abort if they get the
 * address of a string in RAM.
 */

#ifndef __STUB_ARDUINO_H
#define __STUB_ARDUINO_H

#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

#define FLASH_BIT  ((uintptr_t)1 << 52)  // Not in the top byte, which ARM processors ignore
#define DEC        10

class __FlashStringHelper;

#define F(s)  (reinterpret_cast<const __FlashStringHelper *>(reinterpret_cast<uintptr_t>(s) | FLASH_BIT))

/*
 * Convert a flash address to the address on the host
 */
inline const char *flashToHost (const void *p) {
  uintptr_t addr = reinterpret_cast<uintptr_t>(p);
  if (!(addr & FLASH_BIT)) {
    fprintf (stderr, "flash access with a RAM address\n");
    abort ();
  }
  return reinterpret_cast<const char *>(addr & ~FLASH_BIT);
}

inline int snprintf_P (char *buf, size_t size, const char *fmt, ...) {
  va_list args;
  va_start (args, fmt);
  int n = vsnprintf (buf, size, flashToHost (fmt), args);
  va_end (args);
  return n;
}

extern uint32_t stubMillis;
inline uint32_t millis (void) { return stubMillis; }

struct SerialStub {
  std::string out;
  void print   (const char *s) { out += s; }
  void print   (const __FlashStringHelper *s)   { out += flashToHost (s); }
  void println (const __FlashStringHelper *s)   { print (s); out += "\n"; }
  void print   (char c)        { out += c; }
  void print   (long v, int)   { out += std::to_string (v); }
  void println (const char *s) { out += s; out += "\n"; }
  void println (long v, int)   { out += std::to_string (v) + "\n"; }
  void println (void)          { out += "\n"; }
};
extern SerialStub Serial;

#endif // __STUB_ARDUINO_H
