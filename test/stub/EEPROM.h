/*
 * Host replacement for the Arduino EEPROM library: 1 KB of memory that counts the written
 * bytes (3.4 ms each on the ATmega328P), aborts on an access out of range and can simulate
 * a power loss
 */

#ifndef __STUB_EEPROM_H
#define __STUB_EEPROM_H

#include <stdint.h>
#include <stdlib.h>

struct PowerLoss {};         // thrown instead of a write when the power fails

struct EepromStub {
  uint8_t data[1024];
  long    writes;            // bytes written
  long    writesToPowerLoss; // remaining writes until the power fails, -1: never

  uint16_t length (void) { return sizeof data; }

  uint8_t read (uint16_t addr) {
    if (addr >= sizeof data) abort ();
    return data[addr];
  }

  void write (uint16_t addr, uint8_t value) {
    if (addr >= sizeof data) abort ();
    if (writesToPowerLoss == 0) throw PowerLoss ();
    if (writesToPowerLoss > 0) writesToPowerLoss--;
    data[addr] = value;
    writes++;
  }
};
extern EepromStub EEPROM;

#endif // __STUB_EEPROM_H
