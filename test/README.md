# Tests of the Trace Library

Unit tests that run on the host. They compile the unmodified `Trace.cpp` against small replacements of the Arduino core and the EEPROM library (`stub/`). They need only a C++11 compiler and take a few seconds.

## Running the tests

From the root of the library:

```sh
make -C test                  # build and run all tests
make -C test FILTER=wrap      # only the tests whose name contains "wrap"
make -C test TRACE_DIR=<dir>  # test another version of Trace.cpp and Trace.h
make -C test clean            # remove the build output
```

The exit code is not 0 if a test fails. The tests are built with the address and undefined behaviour sanitizers, which also end the run if they find an error.

## Tests

### `test_time.cpp`: printed time

| Test | Checks |
|---|---|
| `time_format_100ms`, `time_format_1s`, `time_format_10s`, `time_format_1min` | format of every resolution, the time is rounded down |
| `time_units_carry_over` | seconds, minutes, hours and days carry over, up to three digits for the days |
| `time_range` | the time starts again at 0 after 2^24 periods, the messages stay in order |
| `time_stands_still_while_stopped` | `stop ()` stops the time and ignores messages, `start ()` continues, a second `start ()` has no effect |
| `time_restarts_after_reset` | `reset ()` sets the time to 0 and stops, older messages keep their time |
| `time_catches_up_after_blocked_loop` | one call of `loopHandler ()` after a long time is enough |
| `time_now_is_up_to_date` | the current time printed by `dump ()` includes the time since the last `loopHandler ()` |
| `time_millis_rollover` | the time goes on when `millis ()` overflows after 49 days |

### `test_buffer.cpp`: circular buffer in EEPROM

| Test | Checks |
|---|---|
| `buffer_erased_prints_only_the_time` | an erased EEPROM contains no messages, nothing is written |
| `buffer_messages` | output with and without a value, messages that are not in the table are not printed |
| `buffer_without_message_list` | without a table, the message is printed as a character |
| `buffer_messages_in_flash` | texts in flash from a function, messages without a text, a text longer than the print buffer, callback, change back to a table in RAM |
| `buffer_size_zero` | a buffer of size 0 writes and prints nothing |
| `buffer_overflow` | the newest messages stay, in the right order |
| `buffer_kept_over_power_up` | messages are kept, new ones are added behind them |
| `buffer_invalid_index` | an invalid buffer index in EEPROM is replaced by 0 |
| `buffer_memory_range` | only 4 * `bufSize` + 5 bytes are written, the largest buffer up to the end of the EEPROM works |
| `buffer_dump_latest` | `dump (n)` prints the latest n messages with the right time |
| `buffer_dump_callback` | the callback is called once per buffer entry |
| `wrap_idle_writes_nothing` | nothing is written while there are no messages, the next message has the right time |
| `wrap_new_session` | the wrap-around count of the last session is not used after a power-up |
| `wrap_service_entry_overwritten` | messages keep their time when the service entry is overwritten, also after a power-up |
| `wrap_old_library_version` | messages of older library versions are printed with a dash for the days |

### `test_level.cpp`: trace level

| Test | Checks |
|---|---|
| `level_erased_eeprom` | default level with an erased EEPROM, which is not written |
| `level_invalid_in_eeprom` | all 256 values in EEPROM: a value out of range selects the default |
| `level_set_invalid` | `setLevel ()` with a value out of range, also negative or a multiple of 256, selects and stores the default |
| `level_kept_over_power_up` | every valid level is stored |
| `level_written_only_if_changed` | one EEPROM byte per change, none for the same level |
| `level_before_initialize` | `setLevel ()` before `initialize ()` does not write to EEPROM |
| `level_independent_of_messages` | messages do not change the level, and the level does not change the messages |
| `level_of_messages` | only messages up to the trace level are written, for all combinations |
| `level_numbers` | the numbers of the levels, which are stored in EEPROM, and the size of the type |
| `level_text` | name of every level, and of the default after an invalid value |
| `level_off_writes_nothing` | a message that is not logged writes nothing, also no service entry, and the time goes on |

### `test_cost.cpp`: EEPROM bytes written

A byte takes 3.4 ms on the ATmega328P, which is nearly the whole execution time of `log ()`.

| Test | Checks |
|---|---|
| `cost_message` | 4 bytes per message in a full buffer |
| `cost_message_after_wrap_around` | 3 more bytes for a service entry, only once |

### `test_random.cpp`: random sequences

| Test | Checks |
|---|---|
| `random_against_model` | messages, pauses, resets and power-ups compared with a simple model, 50 sequences for each resolution |
| `random_power_loss` | the power fails at a random write: the last completed message always has its time |

## Adding a test

- Write `TEST (<area>_<what is checked>)` in the file of its area, or in a new `test_<area>.cpp`, which the `Makefile` finds by itself. Checks: `CHECK (condition)`, `CHECK_EQ (actual, expected)`, `CHECK_STR (actual, expected)`.
- Add it to the tables above.
- A new behaviour or a bug fix gets a test that fails without it: check this with a changed copy of the library and `TRACE_DIR`.

`helpers.h` has an erased EEPROM, a device whose time the test controls (`Device`), and the output of `dump ()` as a string.

## Limits of the simulation

- `stub/Arduino.h` models the flash as a separate memory: a text in flash that is read like a text in RAM crashes, and the other way round.
- The write time of the EEPROM is not simulated, only the number of written bytes is counted.
- The sizes of `int` and of pointers are those of the host. Overflows of 16 bit calculations on the AVR are not found.
- The Arduino IDE compiles all files below the `src` folder of a sketch: put the whole content of every source file between `#ifndef ARDUINO` and `#endif`.
