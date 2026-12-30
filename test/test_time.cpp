/*
 * Printed time: format and range of every resolution, start, stop, reset, blocked loop
 */

#ifndef ARDUINO

#include "test.h"
#include "helpers.h"


TEST (time_format_100ms) {
  eraseEeprom ();
  Device d (TRACE_100MS);
  d.run (134399);                         // rounded down
  d.trace.log (1, 5);
  CHECK_STR (dump (d.trace), "  0d 00:02:14.3  Event 5\n  0d 00:02:14.3  now\n\n");
}


TEST (time_format_1s) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.run (134999);
  d.trace.log (1, 5);
  CHECK_STR (dump (d.trace), "  0d 00:02:14  Event 5\n  0d 00:02:14  now\n\n");
}


TEST (time_format_10s) {
  eraseEeprom ();
  Device d (TRACE_10S);
  d.run (139999);
  d.trace.log (1, 5);
  CHECK_STR (dump (d.trace), "  0d 00:02:10  Event 5\n  0d 00:02:10  now\n\n");
}


TEST (time_format_1min) {
  eraseEeprom ();
  Device d (TRACE_1MIN);
  d.run (179999);
  d.trace.log (1, 5);
  CHECK_STR (dump (d.trace), "  0d 00:02  Event 5\n  0d 00:02  now\n\n");
}


TEST (time_units_carry_over) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.run (59000);     d.trace.log (1, 0);
  d.run (1000);      d.trace.log (1, 1);
  d.run (3539000);   d.trace.log (1, 2);
  d.run (1000);      d.trace.log (1, 3);
  d.run (82799000);  d.trace.log (1, 4);
  d.run (1000);      d.trace.log (1, 5);
  d.run (99 * DAY);  d.trace.log (1, 6);
  CHECK_STR (dump (d.trace),
             "  0d 00:00:59  Event 0\n"
             "  0d 00:01:00  Event 1\n"
             "  0d 00:59:59  Event 2\n"
             "  0d 01:00:00  Event 3\n"
             "  0d 23:59:59  Event 4\n"
             "  1d 00:00:00  Event 5\n"
             "100d 00:00:00  Event 6\n"
             "100d 00:00:00  now\n\n");
}


// The time starts again at 0 after 2^24 periods, later messages are still in order.
// The message at the start matters: the wrap-around count 0xFFFF stands for "no service
// entry yet", so a first message with exactly this count would have no time.
TEST (time_range) {
  const TracePeriod_t periods[] = { TRACE_100MS, TRACE_1S, TRACE_10S };
  for (TracePeriod_t period : periods) {
    uint64_t range = (uint64_t)period << 24;
    eraseEeprom ();
    Device d (period);
    d.trace.log (1, 0);
    d.run (range - period);
    d.trace.log (1, 1);
    d.run (period);
    d.trace.log (1, 2);
    CHECK_STR (dump (d.trace), eventStr (0, period, 0) + eventStr (range - period, period, 1) + eventStr (0, period, 2) + timeStr (0, period) + "now\n\n");
  }
}


TEST (time_stands_still_while_stopped) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.run (5000);
  d.trace.stop ();
  d.run (60000);
  d.trace.log (1, 1);                     // ignored
  CHECK_STR (dump (d.trace), "  0d 00:00:05  now\n\n");
  d.trace.start ();
  d.run (1500);
  d.trace.start ();                       // no effect while active, also not on the current period
  d.run (500);
  d.trace.log (1, 2);
  CHECK_STR (dump (d.trace), "  0d 00:00:07  Event 2\n  0d 00:00:07  now\n\n");
}


TEST (time_restarts_after_reset) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.run (10 * DAY);
  d.trace.log (1, 1);
  d.trace.reset ();
  d.trace.log (1, 2);                     // reset () also stops
  d.trace.start ();
  d.trace.log (1, 3);
  d.run (3000);
  d.trace.log (1, 4);
  CHECK_STR (dump (d.trace),
             " 10d 00:00:00  Event 1\n"
             "  0d 00:00:00  Event 3\n"
             "  0d 00:00:03  Event 4\n"
             "  0d 00:00:03  now\n\n");
}


// One loop pass after a long time: the clock catches up at once
TEST (time_catches_up_after_blocked_loop) {
  eraseEeprom ();
  Device d (TRACE_1S);
  stubMillis += 700000;
  d.trace.loopHandler ();
  d.trace.log (1, 1);
  CHECK_STR (dump (d.trace), "  0d 00:11:40  Event 1\n  0d 00:11:40  now\n\n");
}


// The current time printed by dump () includes the time since the last loop pass
TEST (time_now_is_up_to_date) {
  eraseEeprom ();
  Device d (TRACE_1S);
  stubMillis += 9000;
  CHECK_STR (dump (d.trace), "  0d 00:00:09  now\n\n");
}


TEST (time_millis_rollover) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.run (0xFFFFFFFFull - 1500);
  d.trace.log (1, 1);
  uint64_t before = d.ms;
  d.run (5000);
  d.trace.log (1, 2);
  CHECK (stubMillis < 5000);
  CHECK_STR (dump (d.trace), eventStr (before, TRACE_1S, 1) + eventStr (d.ms, TRACE_1S, 2) + timeStr (d.ms, TRACE_1S) + "now\n\n");
}

#endif // ARDUINO
