// Native unit tests for the settings map helpers (main/ithodevice/settings_map.h)
// and the generated maps of the heat pump, the only device with labels past 253.

#include <unity.h>
#include <cstdint>
#include <cstddef>
#include <map>

#include "../../main/ithodevice/settings_map.h"
#include "../../main/ithodevice/devices/wpu.h"

void setUp() {}
void tearDown() {}

static const uint8_t PLAIN[] = {0, 1, 2, 7, 255};
static const uint8_t ESCAPED[] = {0, 253, 254, 0, 254, 9, 5, 255};
static const uint8_t EMPTY[] = {255};

void test_length()
{
  TEST_ASSERT_EQUAL(4, settingsmap::length(PLAIN));
  TEST_ASSERT_EQUAL(5, settingsmap::length(ESCAPED));
  TEST_ASSERT_EQUAL(0, settingsmap::length(EMPTY));
}

void test_label()
{
  TEST_ASSERT_EQUAL(7, settingsmap::label(PLAIN, 3));
  TEST_ASSERT_EQUAL(253, settingsmap::label(ESCAPED, 1));
  TEST_ASSERT_EQUAL(254, settingsmap::label(ESCAPED, 2));
  TEST_ASSERT_EQUAL(263, settingsmap::label(ESCAPED, 3));
  TEST_ASSERT_EQUAL(5, settingsmap::label(ESCAPED, 4));
}

void test_label_out_of_range()
{
  TEST_ASSERT_EQUAL(-1, settingsmap::label(PLAIN, 4));
  TEST_ASSERT_EQUAL(-1, settingsmap::label(EMPTY, 0));
}

void test_wpu_maps_stay_inside_the_label_table()
{
  const int labels = sizeof(ithoWPUSettingsLabels) / sizeof(ithoWPUSettingsLabels[0]);
  int highest = 0;
  for (const uint8_t *map : ithoWPUSettingsMap)
  {
    if (map == nullptr)
      continue;
    const int len = settingsmap::length(map);
    TEST_ASSERT_GREATER_THAN(0, len);
    for (int i = 0; i < len; i++)
    {
      const int l = settingsmap::label(map, i);
      TEST_ASSERT_TRUE(l >= 0 && l < labels);
      if (l > highest)
        highest = l;
    }
  }
  TEST_ASSERT_GREATER_THAN(253, highest);
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_length);
  RUN_TEST(test_label);
  RUN_TEST(test_label_out_of_range);
  RUN_TEST(test_wpu_maps_stay_inside_the_label_table);
  return UNITY_END();
}
