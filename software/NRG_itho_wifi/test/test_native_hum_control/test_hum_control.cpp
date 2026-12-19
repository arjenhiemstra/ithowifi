// Native unit tests for the humidity rise detection (main/ithodevice/hum_control_logic.h).

#include <unity.h>
#include <cstdint>

#include "../../main/ithodevice/hum_control_logic.h"

using namespace humctl;

void setUp() {}
void tearDown() {}

// 1.8 %/min, 3 samples in a row, 2.0 % in total, stop when falling faster than 18 %/min
static const Rule RULE = {18, 3, 20, 180};

void test_valid_hum()
{
  TEST_ASSERT_TRUE(validHum(10));
  TEST_ASSERT_TRUE(validHum(1000));
  TEST_ASSERT_FALSE(validHum(0));
  TEST_ASSERT_FALSE(validHum(1001));
  TEST_ASSERT_FALSE(validHum(0xEFFF)); // never received
}

void test_first_sample_is_only_stored()
{
  Detector d;
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 550, 100000, RULE));
  TEST_ASSERT_EQUAL_INT16(0, d.rate);
}

void test_shower_fires_on_third_rising_sample()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 558, t += 10000, RULE));
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 566, t += 10000, RULE));
  TEST_ASSERT_TRUE(Event::RISE == feed(d, 574, t += 10000, RULE));
  TEST_ASSERT_EQUAL_INT16(48, d.rate); // 0.8 % in 10 s = 4.8 %/min
  TEST_ASSERT_EQUAL_UINT8(0, d.streak);
}

void test_three_rising_samples_with_too_little_rise()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  feed(d, 554, t += 10000, RULE);
  feed(d, 558, t += 10000, RULE);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 562, t += 10000, RULE)); // 1.2 % in total
  // the streak goes on: the fifth sample brings the total to 2.0 %
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 566, t += 10000, RULE));
  TEST_ASSERT_TRUE(Event::RISE == feed(d, 570, t += 10000, RULE));
}

void test_flat_sample_breaks_the_streak()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  feed(d, 560, t += 10000, RULE);
  feed(d, 570, t += 10000, RULE);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 570, t += 10000, RULE));
  TEST_ASSERT_EQUAL_UINT8(0, d.streak);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 580, t += 10000, RULE));
}

void test_slow_rise_does_not_count()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  // 0.2 % per 10 s = 1.2 %/min, below the 1.8 %/min limit
  for (int i = 1; i <= 20; i++)
    TEST_ASSERT_TRUE(Event::NONE == feed(d, 550 + i * 2, t += 10000, RULE));
}

void test_burst_samples_are_ignored()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 600, t + 1000, RULE));
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 650, t + 2000, RULE));
  TEST_ASSERT_EQUAL_INT16(550, d.prev);
  TEST_ASSERT_EQUAL_UINT8(0, d.streak);
}

void test_rate_is_per_minute_for_slow_sensors()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  // one reading per minute, 3 % up each time
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 580, t += 60000, RULE));
  TEST_ASSERT_EQUAL_INT16(30, d.rate);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 610, t += 60000, RULE));
  TEST_ASSERT_TRUE(Event::RISE == feed(d, 640, t += 60000, RULE));
}

void test_old_sample_starts_over()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 550, t, RULE);
  feed(d, 560, t += 10000, RULE);
  feed(d, 570, t += 10000, RULE);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 800, t += MAX_GAP_MS + 1, RULE));
  TEST_ASSERT_EQUAL_UINT8(0, d.streak);
  TEST_ASSERT_EQUAL_INT16(800, d.prev);
}

void test_fast_drop()
{
  Detector d;
  uint32_t t = 100000;
  feed(d, 800, t, RULE);
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 790, t += 10000, RULE)); // 6 %/min down
  TEST_ASSERT_TRUE(Event::DROP == feed(d, 750, t += 10000, RULE)); // 24 %/min down
  Rule noDrop = RULE;
  noDrop.dropRate = 0;
  TEST_ASSERT_TRUE(Event::NONE == feed(d, 700, t += 10000, noDrop));
}

void test_millis_rollover()
{
  Detector d;
  uint32_t t = 0xFFFFFFFFUL - 15000;
  feed(d, 550, t, RULE);
  feed(d, 560, t += 10000, RULE);
  feed(d, 570, t += 10000, RULE); // wrapped
  TEST_ASSERT_TRUE(Event::RISE == feed(d, 580, t += 10000, RULE));
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_valid_hum);
  RUN_TEST(test_first_sample_is_only_stored);
  RUN_TEST(test_shower_fires_on_third_rising_sample);
  RUN_TEST(test_three_rising_samples_with_too_little_rise);
  RUN_TEST(test_flat_sample_breaks_the_streak);
  RUN_TEST(test_slow_rise_does_not_count);
  RUN_TEST(test_burst_samples_are_ignored);
  RUN_TEST(test_rate_is_per_minute_for_slow_sensors);
  RUN_TEST(test_old_sample_starts_over);
  RUN_TEST(test_fast_drop);
  RUN_TEST(test_millis_rollover);
  return UNITY_END();
}
