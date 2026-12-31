// Native unit tests for the 4210 counter label tables. The labels are the MQTT and REST keys
// of the counters, so a rename or a reorder breaks existing integrations.

#include <unity.h>
#include <cstring>
#include <map>

#include "../../main/ithodevice/devices/hru250_300.h"
#include "../../main/ithodevice/devices/wpu.h"

void setUp() {}
void tearDown() {}

static void check(const ithoLabels *labels, size_t len, const ithoLabels *expected, size_t expectedLen)
{
  TEST_ASSERT_EQUAL(expectedLen, len);
  for (size_t i = 0; i < len; i++)
  {
    TEST_ASSERT_EQUAL_STRING(expected[i].labelFull, labels[i].labelFull);
    TEST_ASSERT_EQUAL_STRING(expected[i].labelNormalized, labels[i].labelNormalized);
  }
}

void test_hru_labels()
{
  static const ithoLabels expected[] = {
      {"Operating days", "operating-days"},
      {"Operating hours", "operating-hours"},
      {"Filter timer (days)", "filter-timer_days"},
      {"Filter cleaned (count)", "filter-cleaned_count"},
      {"Lifespan counter (h)", "lifespan-counter_h"}};
  TEST_ASSERT_EQUAL(sizeof(ithoHRU250_300CounterLabels) / sizeof(ithoHRU250_300CounterLabels[0]), ithoHRU250_300CounterLabelLength);
  check(ithoHRU250_300CounterLabels, ithoHRU250_300CounterLabelLength, expected, 5);
}

void test_wpu_labels_unchanged()
{
  // the first five are the ones an HRU 250/300 was published under before it had its own labels
  static const ithoLabels expected[] = {
      {"CH pump on (h)", "ch-pump-on_h"},
      {"Source pump on (h)", "source-pump-on_h"},
      {"DHW pump on (h)", "dhw-pump-on_h"},
      {"Compressor on (h)", "compressor-on_h"},
      {"Electrical element on (h)", "electrical-element-on_h"}};
  TEST_ASSERT_EQUAL(26, ithoWPUCounterLabelLength);
  TEST_ASSERT_EQUAL(sizeof(ithoWPUCounterLabels) / sizeof(ithoWPUCounterLabels[0]), ithoWPUCounterLabelLength);
  check(ithoWPUCounterLabels, 5, expected, 5);
}

// The counters share one JSON object with the 2401 status, an equal key would overwrite a status value
void test_hru_labels_differ_from_status_labels()
{
  for (const ithoLabels &counter : ithoHRU250_300CounterLabels)
  {
    for (const ithoLabels &status : ithoHRU250_300StatusLabels)
    {
      TEST_ASSERT_NOT_EQUAL(0, strcmp(counter.labelFull, status.labelFull));
      TEST_ASSERT_NOT_EQUAL(0, strcmp(counter.labelNormalized, status.labelNormalized));
    }
  }
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_hru_labels);
  RUN_TEST(test_wpu_labels_unchanged);
  RUN_TEST(test_hru_labels_differ_from_status_labels);
  return UNITY_END();
}
