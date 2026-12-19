// Native unit tests for the CO2 control calculation (main/ithodevice/co2_control_logic.h).

#include <unity.h>
#include <cstdint>

#include "../../main/ithodevice/co2_control_logic.h"

using namespace co2ctl;

void setUp() {}
void tearDown() {}

static const Curve CURVE = {800, 1200, 20, 100};

void test_valid_ppm()
{
  TEST_ASSERT_TRUE(validPpm(400));
  TEST_ASSERT_TRUE(validPpm(10000));
  TEST_ASSERT_FALSE(validPpm(0));
  TEST_ASSERT_FALSE(validPpm(0x7FFF)); // sensor starting
  TEST_ASSERT_FALSE(validPpm(0xEFFF)); // never received
}

void test_target_below_and_above()
{
  TEST_ASSERT_EQUAL_UINT8(20, targetPercent(400, CURVE));
  TEST_ASSERT_EQUAL_UINT8(20, targetPercent(800, CURVE));
  TEST_ASSERT_EQUAL_UINT8(100, targetPercent(1200, CURVE));
  TEST_ASSERT_EQUAL_UINT8(100, targetPercent(5000, CURVE));
}

void test_target_linear()
{
  TEST_ASSERT_EQUAL_UINT8(60, targetPercent(1000, CURVE));
  TEST_ASSERT_EQUAL_UINT8(40, targetPercent(900, CURVE));
  TEST_ASSERT_EQUAL_UINT8(21, targetPercent(805, CURVE));
}

void test_target_bad_curve()
{
  const Curve flat = {800, 800, 20, 100};
  TEST_ASSERT_EQUAL_UINT8(20, targetPercent(700, flat));
  TEST_ASSERT_EQUAL_UINT8(100, targetPercent(800, flat));
  const Curve inverted = {800, 1200, 60, 40};
  TEST_ASSERT_EQUAL_UINT8(60, targetPercent(1000, inverted));
}

void test_ramp()
{
  TEST_ASSERT_EQUAL_UINT8(24, rampToward(20, 100, 4));
  TEST_ASSERT_EQUAL_UINT8(96, rampToward(100, 20, 4));
  TEST_ASSERT_EQUAL_UINT8(22, rampToward(20, 22, 4));
  TEST_ASSERT_EQUAL_UINT8(20, rampToward(22, 20, 4));
  TEST_ASSERT_EQUAL_UINT8(100, rampToward(20, 100, 0)); // no limit
  TEST_ASSERT_EQUAL_UINT8(50, rampToward(50, 50, 4));
}

void test_curve_position()
{
  TEST_ASSERT_EQUAL_UINT8(0, curvePosition(10, CURVE));
  TEST_ASSERT_EQUAL_UINT8(0, curvePosition(20, CURVE));
  TEST_ASSERT_EQUAL_UINT8(50, curvePosition(60, CURVE));
  TEST_ASSERT_EQUAL_UINT8(100, curvePosition(100, CURVE));
}

void test_steps_with_hysteresis()
{
  TEST_ASSERT_EQUAL_UINT8(0, stepFor(33, 0));
  TEST_ASSERT_EQUAL_UINT8(1, stepFor(34, 0));
  TEST_ASSERT_EQUAL_UINT8(1, stepFor(30, 1)); // stays medium just below the limit
  TEST_ASSERT_EQUAL_UINT8(0, stepFor(27, 1));
  TEST_ASSERT_EQUAL_UINT8(2, stepFor(67, 1));
  TEST_ASSERT_EQUAL_UINT8(2, stepFor(62, 2)); // stays high just below the limit
  TEST_ASSERT_EQUAL_UINT8(1, stepFor(60, 2));
  TEST_ASSERT_EQUAL_UINT8(0, stepFor(10, 2));
  TEST_ASSERT_EQUAL_UINT8(2, stepFor(100, 0));
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_valid_ppm);
  RUN_TEST(test_target_below_and_above);
  RUN_TEST(test_target_linear);
  RUN_TEST(test_target_bad_curve);
  RUN_TEST(test_ramp);
  RUN_TEST(test_curve_position);
  RUN_TEST(test_steps_with_hysteresis);
  return UNITY_END();
}
