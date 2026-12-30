/*
 * Random sequences of messages, pauses, resets and power-ups with a small buffer, compared
 * with a simple model that remembers every message; and power losses during a write
 */

#ifndef ARDUINO

#include <cstdlib>
#include <random>
#include <vector>
#include "test.h"
#include "helpers.h"

static const TracePeriod_t PERIODS[] = { TRACE_100MS, TRACE_1S, TRACE_10S, TRACE_1MIN };
static const unsigned SIZE = 20;     // buffer size


// Pause between two messages: mostly short, sometimes several wrap-arounds of the timestamp
static uint64_t randomPause (std::mt19937 &r, uint32_t period) {
  return r () % 3 ? r () % (period * 20) : (uint64_t)(r () % 900) * period;
}


// Every dump contains exactly the expected messages with the right time
static void compareWithModel (TracePeriod_t period, unsigned seed) {
  struct Entry { bool service; std::string line; };
  std::vector<Entry> model;          // everything written so far
  std::mt19937 r (seed);
  bool serviceOverwritten = false;

  eraseEeprom ();
  for (int boot = 0; boot < 6; boot++) {
    Device d (period, SIZE);
    uint64_t lastWraps = 0;
    bool first = true;
    for (int i = 0; i < 40; i++) {
      d.run (randomPause (r, period));
      if (r () % 25 == 0) { d.trace.reset (); d.trace.start (); d.ms = 0; first = true; }

      uint64_t wraps = d.ms / period / 256;
      if (first || wraps != lastWraps) model.push_back ({ true, "" });
      first = false;
      lastWraps = wraps;
      uint16_t value = (uint16_t)r ();
      model.push_back ({ false, eventStr (d.ms, period, value) });
      d.trace.log (1, value);

      std::string expected;
      size_t oldest = model.size () > SIZE ? model.size () - SIZE : 0;
      if (!model[oldest].service) serviceOverwritten = true;
      for (size_t k = oldest; k < model.size (); k++) expected += model[k].line;
      expected += timeStr (d.ms, period) + "now\n\n";
      std::string actual = dump (d.trace);
      CHECK_STR (actual, expected);
      if (actual != expected) {
        std::printf ("    period %u ms, seed %u, power-up %d, message %d\n", (unsigned)period, seed, boot, i);
        return;
      }
    }
  }
  CHECK (serviceOverwritten);
}

TEST (random_against_model) {
  for (TracePeriod_t period : PERIODS)
    for (unsigned seed = 1; seed <= 50; seed++) compareWithModel (period, seed);
}


// The power fails at a random write, again and again. The message being written may be lost and
// the oldest messages may be corrupted, but the last completed message always has its time.
static void powerLoss (TracePeriod_t period, unsigned seed) {
  std::vector<std::string> lines;    // line of message number <value>
  std::mt19937 r (seed);
  long completed = -1;

  eraseEeprom ();
  for (int boot = 0; boot < 200; boot++) {
    {
      Device d (period, SIZE);
      EEPROM.writesToPowerLoss = r () % 60;
      try {
        for (;;) {
          d.run (randomPause (r, period));
          lines.push_back (eventStr (d.ms, period, lines.size ()));
          d.trace.log (1, (uint16_t)(lines.size () - 1));
          completed = (long)lines.size () - 1;
        }
      }
      catch (PowerLoss &) {}
      EEPROM.writesToPowerLoss = -1;
    }
    Device d (period, SIZE);
    std::string actual = dump (d.trace);
    if (completed >= 0 && actual.find (lines[completed]) == std::string::npos) {
      CHECK (!"last completed message is missing or has a wrong time");
      std::printf ("    period %u ms, seed %u, power-up %d, expected %s%s", (unsigned)period, seed, boot, lines[completed].c_str (), actual.c_str ());
      return;
    }
  }
}

TEST (random_power_loss) {
  for (TracePeriod_t period : PERIODS)
    for (unsigned seed = 1; seed <= 50; seed++) powerLoss (period, seed);
}

#endif // ARDUINO
