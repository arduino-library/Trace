/*
 * Trace level: stored in EEPROM behind the wrap-around count, and levels of the messages
 */

#ifndef ARDUINO

#include "test.h"
#include "helpers.h"

static const uint16_t SIZE       = 20;
static const uint16_t LEVEL_ADDR = ADDR + 2 + 4 * SIZE + 2;


/*
 * Power-up of the object Trace of the library, the EEPROM is kept
 */
static void powerUp (void) {
  stubMillis = 0;
  Trace = TraceClass ();
  Trace.initialize (ADDR, SIZE, TRACE_1S, msgList, MSG_LIST_SIZE);
}


/*
 * Values of the messages in the trace, separated by spaces
 */
static std::string values (void) {
  std::string in = dump (Trace), out;
  for (size_t p = 0; (p = in.find ("Event ", p)) != std::string::npos; ) {
    p += 6;
    out += in.substr (p, in.find ('\n', p) - p) + " ";
  }
  return out;
}


TEST (level_erased_eeprom) {
  eraseEeprom ();
  powerUp ();
  CHECK_EQ (Trace.getLevel (), TRACE_LEVEL_DEFAULT);
  CHECK_EQ (EEPROM.writes, 0);       // only read, not stored
}


// Any value out of range in EEPROM selects the default
TEST (level_invalid_in_eeprom) {
  eraseEeprom ();
  for (int level = 0; level <= 255; level++) {
    EEPROM.data[LEVEL_ADDR] = level;
    powerUp ();
    CHECK_EQ (Trace.getLevel (), level <= TRACE_LEVEL_MAX ? level : TRACE_LEVEL_DEFAULT);
  }
}


// Any value out of range selects the default and stores it, also multiples of 256
TEST (level_set_invalid) {
  eraseEeprom ();
  powerUp ();
  const int levels[] = { TRACE_LEVEL_MAX + 1, 255, 256, 258, 32767, -1, -256, -32768 };
  for (int level : levels) {
    Trace.setLevel (0);
    Trace.setLevel (level);
    CHECK_EQ (Trace.getLevel (), TRACE_LEVEL_DEFAULT);
    CHECK_EQ (EEPROM.data[LEVEL_ADDR], TRACE_LEVEL_DEFAULT);
  }
}


TEST (level_kept_over_power_up) {
  eraseEeprom ();
  for (int level = 0; level <= TRACE_LEVEL_MAX; level++) {
    powerUp ();
    Trace.setLevel (level);
    CHECK_EQ (Trace.getLevel (), level);
    CHECK_EQ (EEPROM.data[LEVEL_ADDR], level);
    powerUp ();
    CHECK_EQ (Trace.getLevel (), level);
  }
}


TEST (level_written_only_if_changed) {
  eraseEeprom ();
  powerUp ();
  Trace.setLevel (2);
  CHECK_EQ (EEPROM.writes, 1);
  Trace.setLevel (2);
  CHECK_EQ (EEPROM.writes, 1);
  Trace.setLevel (0);
  CHECK_EQ (EEPROM.writes, 2);
}


// The level of an object that is not initialized must not overwrite the data of the application
TEST (level_before_initialize) {
  eraseEeprom ();
  TraceClass t;
  CHECK_EQ (t.getLevel (), TRACE_LEVEL_DEFAULT);
  t.setLevel (0);
  CHECK_EQ (t.getLevel (), 0);
  CHECK_EQ (EEPROM.writes, 0);
}


// The messages and their wrap-around count do not touch the level, and the other way round
TEST (level_independent_of_messages) {
  eraseEeprom ();
  Device d (TRACE_1S, SIZE);
  d.trace.setLevel (2);
  d.run (3 * DAY);
  std::string expected;
  for (int i = 0; i < 100; i++) {
    d.log (1, i);
    if (i >= 100 - SIZE) expected += eventStr (3 * DAY, TRACE_1S, i);
  }
  CHECK_EQ (EEPROM.data[LEVEL_ADDR], 2);
  d.trace.setLevel (0);
  d.trace.setLevel (3);
  CHECK_STR (dump (d.trace), expected + "  3d 00:00:00  now\n\n");
}


// One message of every level, the value is <tens> and the number of the level
static void logAll (int tens) {
  Trace.log (TRACE_ERROR, 1, tens + 1);
  Trace.log (TRACE_INFO,  1, tens + 2);
  Trace.log (TRACE_DEBUG, 1, tens + 3);
}


// Only messages up to the trace level are written
TEST (level_of_messages) {
  eraseEeprom ();
  powerUp ();
  logAll (10);                       // erased EEPROM: default level
  Trace.setLevel (TRACE_DEBUG);
  logAll (20);
  Trace.setLevel (TRACE_OFF);
  logAll (30);
  Trace.setLevel (TRACE_ERROR);
  logAll (40);
  Trace.setLevel (TRACE_INFO);
  logAll (50);
  Trace.log (TRACE_INFO, 1);         // without a value
  Trace.log (TRACE_DEBUG, 1);
  CHECK_STR (values (), "11 12 21 22 23 41 51 52 0 ");
}


// The numbers are stored in EEPROM and entered by the user: they must not change
TEST (level_numbers) {
  CHECK_EQ ((int)TRACE_OFF,   0);
  CHECK_EQ ((int)TRACE_ERROR, 1);
  CHECK_EQ ((int)TRACE_INFO,  2);
  CHECK_EQ ((int)TRACE_DEBUG, 3);
  CHECK_EQ ((int)TRACE_LEVEL_DEFAULT, 2);
  CHECK_EQ ((int)TRACE_LEVEL_MAX, 3);
  CHECK_EQ (sizeof (TraceLevel_e), 1u);
}


TEST (level_text) {
  const char *names[] = { "OFF", "ERROR", "INFO", "DEBUG" };
  eraseEeprom ();
  powerUp ();
  for (int level = 0; level <= TRACE_LEVEL_MAX; level++) {
    Trace.setLevel (level);
    CHECK_STR (flashToHost (Trace.getLevelText ()), names[level]);
  }
  Trace.setLevel (TRACE_LEVEL_MAX + 1);
  CHECK_STR (flashToHost (Trace.getLevelText ()), "INFO");
}


// A message that is not logged writes nothing, also no service entry
TEST (level_off_writes_nothing) {
  eraseEeprom ();
  Device d (TRACE_1S, SIZE);
  d.trace.setLevel (TRACE_OFF);
  long writes = EEPROM.writes;
  d.log (1, 1);
  d.run (3 * DAY);
  d.log (1, 2);
  CHECK_EQ (EEPROM.writes, writes);
  // The time goes on
  d.trace.setLevel (TRACE_INFO);
  d.log (1, 3);
  CHECK_STR (dump (d.trace), eventStr (3 * DAY, TRACE_1S, 3) + "  3d 00:00:00  now\n\n");
}

#endif // ARDUINO
