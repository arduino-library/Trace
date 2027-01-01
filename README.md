# Trace

This library provides a simple mechanism for tracing events into a circular buffer. 

Main features:

* The trace data and the trace pointer are saved in EEPROM
* Tracing is seamlessly resumed following a system reboot
* Every message is printed with the time since power-up, or since the last call of `reset ()`

## Timestamps

The timestamp resolution is selected with the `period` parameter of `initialize ()`, which also selects the printed format:

| `TracePeriod_e` | Resolution | Time range | Printed as |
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

EEPROM layout, starting at `eepromAddr`: buffer index (2 bytes), messages (4 bytes each), wrap-around count of the oldest messages (2 bytes), trace level (1 byte).

The message codes `0xFE` and `0xFF` are reserved.

## Trace level

Every message has a level, and `log ()` writes it only if the trace level is at least as high. The library keeps the trace level in EEPROM, so the application does not need to store it:

| `TraceLevel_e` | Number | Messages that are written |
|---|---|---|
| `TRACE_OFF` | 0 | none |
| `TRACE_ERROR` | 1 | only errors |
| `TRACE_INFO` | 2 | also normal events (default) |
| `TRACE_DEBUG` | 3 | also details |

```cpp
Trace.log (TRACE_INFO,  TRC_POWER_ON);
Trace.log (TRACE_DEBUG, TRC_PUMP_ON, current);  // with a value

Trace.setLevel (TRACE_DEBUG);
Trace.setLevel (atoi (argv[1]));                // also as a number, e.g. from a serial command
Trace.getLevel ();                              // number
Serial.println (Trace.getLevelText ());         // name: OFF, ERROR, INFO or DEBUG, stored in flash
```

* Any other number selects the default, in `setLevel ()` as well as in EEPROM, e.g. if the level has never been set.
* Call `setLevel ()` after `initialize ()`.
* Do not use `TRACE_OFF` as the level of a message: it would always be written.
* The level is stored behind the buffer: set it again after changing the buffer size or `eepromAddr`, otherwise an old byte is used if it is a valid level, and the trace may be disabled.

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

The parameter `periodMs` of `initialize ()` was replaced by `period` of the type `TracePeriod_e`, e.g. `TRACE_1MIN` instead of `60000`. The trace needs 3 more bytes in EEPROM, behind the buffer: 2 for the wrap-around count and 1 for the trace level.

The library defines the object `Trace`: remove the definition `TraceClass Trace;` from the application, otherwise the linker reports a multiple definition.

`log ()` has the level as a new first parameter: `log (TRACE_INFO, 'E', 1)` instead of `log ('E', 1)`. The compiler reports calls without a level.

An application that has its own trace level can replace it by `setLevel ()` and `getLevel ()`. The level starts at `TRACE_INFO`, a level stored by the application is not taken over.

Messages written by an older version of the library remain readable. Only their 8 bit timestamp is known, but not the number of wrap-arounds: the time since the last wrap-around is printed, with a dash for the days, e.g. `-d 00:40`. This requires that the 2 bytes behind the buffer have never been used (`0xFFFF`). If they have, then the old messages are printed with a wrong time until they are overwritten; new messages are not affected.

## Tests

`make -C test` builds and runs the unit tests on the host. See [test/README.md](test/README.md) for the options and a description of all tests.

## Usage

Usage examples:

* https://github.com/microfarad-de/li-charger
* https://github.com/microfarad-de/fridge-controller

Git commands:

* `git submodule add ssh://git@github.com/arduino-library/Trace src/Trace`
* `git submodule add https://github.com/arduino-library/Trace src/Trace`
