/*
 * Circular buffer in EEPROM: message output, overflow, power-up, reserved memory, and the
 * service entries with the wrap-around count
 */

#ifndef ARDUINO

#include <cstring>
#include "test.h"
#include "helpers.h"


TEST (buffer_erased_prints_only_the_time) {
  eraseEeprom ();
  Device d (TRACE_1S);
  CHECK_STR (dump (d.trace), "  0d 00:00:00  now\n\n");
  CHECK_EQ (EEPROM.writes, 0);
}


TEST (buffer_messages) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.trace.log (0);
  d.trace.log (1, 0);
  d.trace.log (1, 65535);
  d.trace.log (2, 7);                     // not in the message list: not printed
  CHECK_STR (dump (d.trace),
             "  0d 00:00:00  Power on\n"
             "  0d 00:00:00  Event 0\n"
             "  0d 00:00:00  Event 65535\n"
             "  0d 00:00:00  now\n\n");
}


TEST (buffer_without_message_list) {
  eraseEeprom ();
  Device d (TRACE_1S, 10, nullptr);
  d.trace.log ('E', 5);
  d.trace.log ('*');
  CHECK_STR (dump (d.trace), "  0d 00:00:00  E 5\n  0d 00:00:00  * 0\n  0d 00:00:00  now\n\n");
}


static int callbacks;
static void countCallback (void) { callbacks++; }

// Message strings in flash, there is no message 1
static const __FlashStringHelper *flashText (uint8_t message) {
  switch (message) {
    case 0:   return F("Power on");
    case 2:   return F("Flash %u");
    case 200: return F("This text is longer than the buffer of the library: %u");
  }
  return nullptr;
}


TEST (buffer_messages_in_flash) {
  eraseEeprom ();
  TraceClass t;
  callbacks = 0;
  t.initialize (ADDR, 20, TRACE_1S, flashText, countCallback);
  t.log (0);
  t.log (1, 5);                           // no such message: not printed
  t.log (2, 65535);
  t.log ((char)200, 7);
  const std::string longLine = std::string ("This text is longer than the buffer of the library: 7").substr (0, TRACE_PRINTF_BUF_SIZE - 1);
  CHECK_STR (dump (t),
             "  0d 00:00:00  Power on\n"
             "  0d 00:00:00  Flash 65535\n"
             "  0d 00:00:00  " + longLine + "\n"
             "  0d 00:00:00  now\n\n");
  CHECK_EQ (callbacks, 20);
  // Messages without a text do not count
  Serial.out.clear ();
  t.dump (3);
  CHECK (Serial.out.find ("Power on") != std::string::npos);
  // Back to strings in RAM
  t.initialize (ADDR, 20, TRACE_1S, msgList, MSG_LIST_SIZE);
  CHECK_STR (dump (t), "  0d 00:00:00  Power on\n  0d 00:00:00  Event 5\n  0d 00:00:00  now\n\n");
}


TEST (buffer_size_zero) {
  eraseEeprom ();
  Device d (TRACE_1S, 0);
  d.trace.log (0);
  CHECK_STR (dump (d.trace), "");
  CHECK_EQ (EEPROM.writes, 0);
}


// The newest messages stay, in the right order
TEST (buffer_overflow) {
  eraseEeprom ();
  Device d (TRACE_1S, 5);
  for (int i = 0; i < 12; i++) d.trace.log (1, i);
  std::string expected;
  for (int i = 7; i < 12; i++) expected += eventStr (0, TRACE_1S, i);
  CHECK_STR (dump (d.trace), expected + "  0d 00:00:00  now\n\n");
}


TEST (buffer_kept_over_power_up) {
  eraseEeprom ();
  { Device d (TRACE_1S); d.run (300 * 1000); d.trace.log (1, 1); }
  { Device d (TRACE_1S); d.run (2000);       d.trace.log (1, 2); }
  Device d (TRACE_1S);
  CHECK_STR (dump (d.trace), "  0d 00:05:00  Event 1\n  0d 00:00:02  Event 2\n  0d 00:00:00  now\n\n");
}


TEST (buffer_invalid_index) {
  eraseEeprom ();
  EEPROM.data[ADDR] = 200;                // first invalid value
  EEPROM.data[ADDR + 1] = 0;
  Device d (TRACE_1S);
  d.trace.log (1, 1);
  CHECK_STR (dump (d.trace), "  0d 00:00:00  Event 1\n  0d 00:00:00  now\n\n");
}


// Only the documented 4 * bufSize + 4 bytes are used
TEST (buffer_memory_range) {
  eraseEeprom ();
  memset (EEPROM.data, 0xA5, sizeof EEPROM.data);
  const uint16_t size = 10, end = ADDR + 4 * size + 4;
  memset (EEPROM.data + ADDR, 0xFF, end - ADDR);
  Device d (TRACE_1S, size);
  for (int i = 0; i < 100; i++) { d.run (100000); d.trace.log (1, 0x1234); }
  for (unsigned a = 0; a < sizeof EEPROM.data; a++) {
    if (a < ADDR || a >= end) CHECK_EQ (EEPROM.data[a], 0xA5);
  }
  // the largest buffer that fits
  eraseEeprom ();
  TraceClass t;
  t.initialize (0, 255, TRACE_1S, msgList, MSG_LIST_SIZE);
  for (int i = 0; i < 600; i++) t.log (1, i);
  CHECK (dump (t).find ("Event 599\n") != std::string::npos);
}


// dump (n) prints the latest n messages with their time. Service entries, erased entries and
// messages without a text do not count.
TEST (buffer_dump_latest) {
  eraseEeprom ();
  Device d (TRACE_1S, 20);
  Serial.out.clear ();
  d.trace.dump (3);
  CHECK_STR (Serial.out, "  0d 00:00:00  now\n\n");

  std::string line[10];
  for (int i = 0; i < 10; i++) {
    d.run (300000);                       // a service entry before every message
    d.trace.log (1, i);
    line[i] = eventStr (d.ms, TRACE_1S, i);
    if (i == 8) d.trace.log (2);          // not in the message list
  }
  const std::string now = timeStr (d.ms, TRACE_1S) + "now\n\n";
  const int counts[] = { 0, 1, 3, 9, 10, 11, 1000 };
  for (int n : counts) {
    // 21 entries in a buffer of 20: message 0 is still there, its service entry is not
    std::string expected;
    for (int i = n < 10 ? 10 - n : 0; i < 10; i++) expected += line[i];
    Serial.out.clear ();
    d.trace.dump (n);
    CHECK_STR (Serial.out, expected + now);
  }
}


// Called once per buffer entry, e.g. to feed the watchdog during a long dump
TEST (buffer_dump_callback) {
  eraseEeprom ();
  TraceClass t;
  callbacks = 0;
  t.initialize (ADDR, 30, TRACE_1S, msgList, MSG_LIST_SIZE, countCallback);
  t.dump ();
  CHECK_EQ (callbacks, 30);
}


// Nothing is written while there are no messages, however long it takes
TEST (wrap_idle_writes_nothing) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.trace.log (0);
  long writes = EEPROM.writes;
  d.run (100 * DAY + 3723000);
  CHECK_EQ (EEPROM.writes, writes);
  d.trace.log (1, 7);
  CHECK_STR (dump (d.trace), "  0d 00:00:00  Power on\n100d 01:02:03  Event 7\n100d 01:02:03  now\n\n");
}


// The wrap-around count of the previous session is not used after a power-up
TEST (wrap_new_session) {
  eraseEeprom ();
  { Device d (TRACE_1S); d.run (100 * DAY); d.trace.log (1, 1); }
  Device d (TRACE_1S);
  d.trace.log (0);
  CHECK_STR (dump (d.trace), "100d 00:00:00  Event 1\n  0d 00:00:00  Power on\n  0d 00:00:00  now\n\n");
}


// Many messages without a wrap-around overwrite the only service entry
TEST (wrap_service_entry_overwritten) {
  eraseEeprom ();
  Device d (TRACE_1S);
  d.run (3 * DAY);
  std::string expected;
  for (int i = 0; i < 1000; i++) {
    d.trace.log (1, i);
    if (i >= 800) expected += eventStr (3 * DAY, TRACE_1S, i);
  }
  CHECK_STR (dump (d.trace), expected + "  3d 00:00:00  now\n\n");
  Device next (TRACE_1S);                 // also after a power-up
  CHECK_STR (dump (next.trace), expected + "  0d 00:00:00  now\n\n");
}


// Messages of library versions without service entries: only the timestamp is known, which
// is the time since its last wrap-around. The days are printed as a dash.
TEST (wrap_old_library_version) {
  eraseEeprom ();
  const uint8_t old[] = { 2, 0, /**/ 17, 0, 0, 0, /**/ 40, 1, 9, 0 };
  memcpy (EEPROM.data + ADDR, old, sizeof old);
  {
    Device d (TRACE_1MIN, 10);
    d.trace.log (1, 3);
    CHECK_STR (dump (d.trace), "  -d 00:17  Power on\n  -d 00:40  Event 9\n  0d 00:00  Event 3\n  0d 00:00  now\n\n");
  }
  eraseEeprom ();
  memcpy (EEPROM.data + ADDR, old, sizeof old);
  Device s (TRACE_1S, 10);
  CHECK_STR (dump (s.trace), "  -d 00:00:17  Power on\n  -d 00:00:40  Event 9\n  0d 00:00:00  now\n\n");
  Device t (TRACE_100MS, 10);
  CHECK_STR (dump (t.trace), "  -d 00:00:01.7  Power on\n  -d 00:00:04.0  Event 9\n  0d 00:00:00.0  now\n\n");
}

#endif // ARDUINO
