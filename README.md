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
  0d 02:17:41  Pump off, current = 1004
  0d 02:31:02  now
```

A trace message takes 4 bytes in EEPROM and contains only an 8 bit timestamp, which wraps around after 256 periods. The number of wrap-arounds is stored in a service entry, which occupies the space of one message and is not printed. It is written together with the next message if the count has changed, and with the first message after a power-up or a reset. Nothing is written while there are no messages. When the buffer is full, the service entry of the oldest messages may already be overwritten: their time is then printed as dashes.

The message codes `0xFE` and `0xFF` are reserved.

## Upgrading

The parameter `periodMs` of `initialize ()` was replaced by `period` of the type `TracePeriod_t`, e.g. `TRACE_1MIN` instead of `60000`. Messages written by an older version of the library remain readable, their time is printed as dashes.

## Usage

Usage examples:

* https://github.com/microfarad-de/li-charger
* https://github.com/microfarad-de/fridge-controller

Git commands:

* `git submodule add ssh://git@github.com/arduino-library/Trace src/Trace`
* `git submodule add https://github.com/arduino-library/Trace src/Trace`
