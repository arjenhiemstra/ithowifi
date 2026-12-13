// Native unit tests for the RF 10D0 filter status helpers (main/cc1101/rf_filter_status.h).
// RP_DUE is a real reply of an Orcon/Itho unit captured 2026-12-12 with ramses_rf; the others are built
// from the same layout to cover the remaining cases.

#include <unity.h>
#include <cstdint>
#include <cstring>

#include "../../main/cc1101/rf_filter_status.h"

using namespace rffilter;

void setUp() {}
void tearDown() {}

// RP 32:xxxxxx -> 37:xxxxxx 10D0 006 0000B4000000: 0 of 180 days left, 0 %
static const uint8_t RP_DUE[6] = {0x00, 0x00, 0xB4, 0x00, 0x00, 0x00};
// 30 of 90 days left, 33.5 % (0x43 = 67 half percent steps)
static const uint8_t RP_PART[6] = {0x00, 0x1E, 0x5A, 0x43, 0x00, 0x00};
// unit without a filter timer
static const uint8_t RP_NA[6] = {0x00, 0xFE, 0xFF, 0xFE, 0x00, 0x00};

void test_decode_filter_due()
{
  Status st;
  TEST_ASSERT_TRUE(decode10D0(RP_DUE, sizeof(RP_DUE), st));
  for (int i = 0; i < FIELDS; i++)
    TEST_ASSERT_TRUE(st.field[i].valid);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, st.field[0].value);
  TEST_ASSERT_EQUAL_FLOAT(180.0f, st.field[1].value);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, st.field[2].value);
}

void test_decode_percent_half_steps()
{
  Status st;
  TEST_ASSERT_TRUE(decode10D0(RP_PART, sizeof(RP_PART), st));
  TEST_ASSERT_EQUAL_FLOAT(30.0f, st.field[0].value);
  TEST_ASSERT_EQUAL_FLOAT(90.0f, st.field[1].value);
  TEST_ASSERT_EQUAL_FLOAT(33.5f, st.field[2].value);
}

void test_decode_not_available()
{
  Status st;
  TEST_ASSERT_TRUE(decode10D0(RP_NA, sizeof(RP_NA), st));
  for (int i = 0; i < FIELDS; i++)
    TEST_ASSERT_FALSE(st.field[i].valid);
}

void test_decode_rejects_short_payloads()
{
  Status st;
  const uint8_t rq[1] = {0x00};          // RQ 10D0 001 00
  const uint8_t reset[2] = {0x00, 0xFF}; // W 10D0 002 00FF
  TEST_ASSERT_FALSE(decode10D0(rq, sizeof(rq), st));
  TEST_ASSERT_FALSE(decode10D0(reset, sizeof(reset), st));
  TEST_ASSERT_FALSE(decode10D0(nullptr, 6, st));
  TEST_ASSERT_TRUE(decode10D0(RP_DUE, MIN_STATUS_LEN, st)); // reserved bytes are not needed
}

void test_replied_since()
{
  TEST_ASSERT_FALSE(repliedSince(0, 1000));      // never replied
  TEST_ASSERT_FALSE(repliedSince(999, 1000));    // reply from before the round
  TEST_ASSERT_TRUE(repliedSince(1000, 1000));
  TEST_ASSERT_TRUE(repliedSince(5001, 1000));
  TEST_ASSERT_TRUE(repliedSince(0x00000010UL, 0xFFFFFFF0UL)); // millis() wrapped after the round started
  TEST_ASSERT_FALSE(repliedSince(0xFFFFFFF0UL, 0x00000010UL));
}

void test_schedule_off()
{
  Schedule s;
  TEST_ASSERT_TRUE(Action::None == s.next(10 * FIRST_ROUND_MS, 0));
}

void test_schedule_first_round_after_boot_delay()
{
  Schedule s;
  TEST_ASSERT_TRUE(Action::None == s.next(FIRST_ROUND_MS - 1, 24));
  TEST_ASSERT_TRUE(Action::Round == s.next(FIRST_ROUND_MS, 24));
}

void test_schedule_retries_then_interval()
{
  Schedule s;
  unsigned long t = FIRST_ROUND_MS;
  s.done(Action::Round, t, 1);
  TEST_ASSERT_TRUE(Action::None == s.next(t + RETRY_MS - 1, 24));
  for (int i = 0; i < RETRIES; i++)
  {
    t += RETRY_MS;
    TEST_ASSERT_TRUE(Action::Retry == s.next(t, 24));
    s.done(Action::Retry, t, 1); // the fan still did not answer
  }
  TEST_ASSERT_TRUE(Action::None == s.next(t + RETRY_MS, 24)); // retries used up
  TEST_ASSERT_TRUE(Action::None == s.next(FIRST_ROUND_MS + 24 * 3600000UL - 1, 24));
  TEST_ASSERT_TRUE(Action::Round == s.next(FIRST_ROUND_MS + 24 * 3600000UL, 24));
}

void test_schedule_stops_retrying_when_all_answered()
{
  Schedule s;
  s.done(Action::Round, FIRST_ROUND_MS, 2);
  const unsigned long t = FIRST_ROUND_MS + RETRY_MS;
  TEST_ASSERT_TRUE(Action::Retry == s.next(t, 1));
  s.done(Action::Retry, t, 0); // nobody left to ask
  TEST_ASSERT_TRUE(Action::None == s.next(t + RETRY_MS, 1));
}

void test_schedule_round_again_when_no_fan_known_yet()
{
  // Right after boot the fan may not have broadcast its status yet: nothing to ask, so look again
  // 30 s later instead of waiting a whole interval
  Schedule s;
  s.done(Action::Round, FIRST_ROUND_MS, 0);
  TEST_ASSERT_TRUE(Action::None == s.next(FIRST_ROUND_MS + RETRY_MS - 1, 24));
  TEST_ASSERT_TRUE(Action::Round == s.next(FIRST_ROUND_MS + RETRY_MS, 24));
  s.done(Action::Round, FIRST_ROUND_MS + RETRY_MS, 1); // the fan is known now
  const uint32_t start = FIRST_ROUND_MS + RETRY_MS;
  TEST_ASSERT_TRUE(Action::Retry == s.next(start + RETRY_MS, 24)); // normal retries from here
  s.done(Action::Retry, start + RETRY_MS, 0);
  TEST_ASSERT_TRUE(Action::None == s.next(start + 2 * RETRY_MS, 24));
  TEST_ASSERT_TRUE(Action::Round == s.next(start + 24 * 3600000UL, 24)); // interval counts from that round
}

void test_ha_value_template()
{
  char tpl[160];
  const int n = valueTemplate("Filter remaining (days)", tpl, sizeof(tpl));
  TEST_ASSERT_TRUE(n > 0 && n < (int)sizeof(tpl));
  TEST_ASSERT_EQUAL_STRING("{{ value_json['Filter remaining (days)'] if value_json['Filter remaining (days)'] is number else 'None' }}", tpl);
  // the longest key fits in the buffer used by the discovery code
  TEST_ASSERT_TRUE(valueTemplate("filter-remaining_perc", tpl, sizeof(tpl)) < (int)sizeof(tpl));
}

void test_ha_sensors()
{
  TEST_ASSERT_EQUAL_STRING("d", HA_SENSORS[0].unit);
  TEST_ASSERT_EQUAL_STRING("duration", HA_SENSORS[0].devClass);
  TEST_ASSERT_EQUAL_STRING("d", HA_SENSORS[1].unit);
  TEST_ASSERT_EQUAL_STRING("%", HA_SENSORS[2].unit);
  TEST_ASSERT_NULL(HA_SENSORS[2].devClass);
  for (int i = 0; i < FIELDS; i++)
    for (int j = i + 1; j < FIELDS; j++)
      TEST_ASSERT_TRUE(strcmp(HA_SENSORS[i].idSuffix, HA_SENSORS[j].idSuffix) != 0); // unique ids
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_decode_filter_due);
  RUN_TEST(test_decode_percent_half_steps);
  RUN_TEST(test_decode_not_available);
  RUN_TEST(test_decode_rejects_short_payloads);
  RUN_TEST(test_replied_since);
  RUN_TEST(test_schedule_off);
  RUN_TEST(test_schedule_first_round_after_boot_delay);
  RUN_TEST(test_schedule_retries_then_interval);
  RUN_TEST(test_schedule_stops_retrying_when_all_answered);
  RUN_TEST(test_schedule_round_again_when_no_fan_known_yet);
  RUN_TEST(test_ha_value_template);
  RUN_TEST(test_ha_sensors);
  return UNITY_END();
}
