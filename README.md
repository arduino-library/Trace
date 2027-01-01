# Trace

This library provides a simple mechanism for tracing events into a circular buffer. 

Main features:

* The trace data and the trace pointer are saved in EEPROM
* Tracing is seamlessly resumed following a system reboot
* Every message is printed with the time since power-up, or since the last call of `reset ()`

## Timestamps

The timestamp resolution is selected with the `period` parameter of `initialize ()`, which also selects the printed format:

| `TracePeriod_t` | Resolution | Time range | Printed as |
|---|---|---|---|
| `TRACE_100MS` | 0.1 s | 19 days | `0d 00:02:14.3` |
| `TRACE_1S` | 1 s | 194 days | `0d 00:02:14` |
| `TRACE_10S` | 10 s | 5 years | `0d 00:02:10` |
| `TRACE_1MIN` | 1 min | 32 years | `0d 00:02` |

Example of a trace dump with `TRACE_1S`:

```
  0d 00:00:00  Power on
  0d 02:14:07  Pump on
  0d 02:17:41  Pump off, current=1004
  0d 02:31:02  now
```

`dump ()` prints all messages, `dump (20)` only the latest 20.

A trace message takes 4 bytes in EEPROM and contains only an 8 bit timestamp, which wraps around after 256 periods. The number of wrap-arounds is stored in a service entry, which occupies the space of one message and is not printed. It is written together with the next message if the count has changed, and with the first message after a power-up or a reset. Nothing is written while there are no messages. When the buffer is full and a service entry is overwritten, its count is kept in a separate EEPROM location behind the buffer, so that the time of the remaining messages is not lost.

Writing a byte to the EEPROM takes 3.4 ms, during which `log ()` blocks. A message takes up to 5 bytes, a service entry 2 or 3 more; bytes that do not change are skipped. If the power fails during `log ()`, the message being written may be lost and the oldest messages may be corrupted.

EEPROM layout, starting at `eepromAddr`: buffer index (2 bytes), messages (4 bytes each), wrap-around count of the oldest messages (2 bytes).

The message codes `0xFE` and `0xFF` are reserved.

## Message texts in flash

The message texts are passed to `initialize ()` either as a table of strings, which occupies RAM, or as a function that returns the text of a message from flash. `F()` does not compile in a global table, but it does in a function:

```cpp
enum TraceMsg_e { TRC_POWER_ON, TRC_PUMP_ON, TRC_COUNT };

const __FlashStringHelper *traceMsgText (uint8_t message) {
  switch ((TraceMsg_e)message) {
    case TRC_POWER_ON: return F("Power on");
    case TRC_PUMP_ON:  return F("Pump on, current=%u");
    case TRC_COUNT:    break;
  }
  return nullptr;  // No such message: not printed
}

Trace.initialize (EEPROM_ADDR, BUF_SIZE, TRACE_1S, traceMsgText);
```

Without a `default` label, the compiler warns if a message of the enum has no text (`-Wall`).

## Upgrading

The parameter `periodMs` of `initialize ()` was replaced by `period` of the type `TracePeriod_t`, e.g. `TRACE_1MIN` instead of `60000`. The trace needs 2 more bytes in EEPROM, behind the buffer.

Messages written by an older version of the library remain readable. Only their 8 bit timestamp is known, but not the number of wrap-arounds: the time since the last wrap-around is printed, with a dash for the days, e.g. `-d 00:40`. This requires that the 2 bytes behind the buffer have never been used (`0xFFFF`). If they have, then the old messages are printed with a wrong time until they are overwritten; new messages are not affected.

## Tests

```sh
make -C test                  # build and run all tests on the host
make -C test FILTER=wrap      # only the tests whose name contains "wrap"
make -C test TRACE_DIR=<dir>  # test another version of Trace.cpp and Trace.h
```

The tests compile the unmodified `Trace.cpp` against small replacements of the Arduino core and the EEPROM library (`test/stub`). They need only a C++11 compiler and take a few seconds. A new behaviour or a bug fix gets a test that fails without it.

| File | Checks |
|---|---|
| `test_time.cpp` | time format and range of every resolution, start, stop, reset, blocked loop, rollover of `millis ()` |
| `test_buffer.cpp` | messages, buffer overflow, power-up, memory range, service entries, messages of older library versions |
| `test_cost.cpp` | number of EEPROM bytes written per message |
| `test_random.cpp` | random sequences compared with a model, power losses during a write |

The Arduino IDE compiles all files below the `src` folder of a sketch: the test sources are therefore empty if `ARDUINO` is defined.

## Usage

Usage examples:

* https://github.com/microfarad-de/li-charger
* https://github.com/microfarad-de/fridge-controller

Git commands:

* `git submodule add ssh://git@github.com/arduino-library/Trace src/Trace`
* `git submodule add https://github.com/arduino-library/Trace src/Trace`
