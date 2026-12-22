// Native unit tests for rf_tx_power.h: TX power of a send remote, "auto" resolved per device type (#448).

#include <unity.h>
#include <cstdint>

#include "../../main/cc1101/rf_tx_power.h"

using rftxpower::defaultFor;
using rftxpower::effective;

void setUp(void) {}
void tearDown(void) {}

void test_default_per_device(void)
{
  const uint8_t inside[] = {0x1B, 0x1C, 0x1D, 0x14, 0x04};
  for (uint8_t id : inside)
    TEST_ASSERT_EQUAL_HEX8(0x03, defaultFor(id));
  TEST_ASSERT_EQUAL_HEX8(0x84, defaultFor(0x0D)); // WPU
  TEST_ASSERT_EQUAL_HEX8(0x84, defaultFor(0x1E)); // HRU 350
  TEST_ASSERT_EQUAL_HEX8(0xC0, defaultFor(0x00)); // no Itho device
}

void test_auto_follows_device(void)
{
  TEST_ASSERT_EQUAL_HEX8(0x03, effective(0, 0x1B));
  TEST_ASSERT_EQUAL_HEX8(0x84, effective(0, 0x0D));
  TEST_ASSERT_EQUAL_HEX8(0xC0, effective(0, 0x00));
}

// the bug of #448: an explicit +10 dBm must not be replaced by the device default
void test_explicit_value_is_kept(void)
{
  TEST_ASSERT_EQUAL_HEX8(0xC0, effective(0xC0, 0x0D));
  TEST_ASSERT_EQUAL_HEX8(0xC0, effective(0xC0, 0x1B));
  TEST_ASSERT_EQUAL_HEX8(0xC5, effective(0xC5, 0x1B));
  TEST_ASSERT_EQUAL_HEX8(0x03, effective(0x03, 0x00));
}

void test_old_never_set_value_becomes_auto(void)
{
  TEST_ASSERT_EQUAL_HEX8(0x00, rftxpower::fromStored(0xC0, false)); // empty or receive slot
  TEST_ASSERT_EQUAL_HEX8(0xC0, rftxpower::fromStored(0xC0, true));  // send remote: chosen
  TEST_ASSERT_EQUAL_HEX8(0x84, rftxpower::fromStored(0x84, false));
  TEST_ASSERT_EQUAL_HEX8(0x00, rftxpower::fromStored(0x00, true));
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_default_per_device);
  RUN_TEST(test_auto_follows_device);
  RUN_TEST(test_explicit_value_is_kept);
  RUN_TEST(test_old_never_set_value_becomes_auto);
  return UNITY_END();
}
