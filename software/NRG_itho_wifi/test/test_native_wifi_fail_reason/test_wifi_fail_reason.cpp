// Native unit tests for the wifi failure reason key (main/managers/wifi_fail_reason.h)

#include <unity.h>
#include <cstring>

#include "../../main/managers/wifi_fail_reason.h"

void setUp() {}
void tearDown() {}

void test_no_reason_is_empty()
{
  TEST_ASSERT_EQUAL_STRING("", wifiFailReasonKey(0));
}

void test_wrong_password()
{
  TEST_ASSERT_EQUAL_STRING("wrong_password", wifiFailReasonKey(15));
  TEST_ASSERT_EQUAL_STRING("wrong_password", wifiFailReasonKey(202));
  TEST_ASSERT_EQUAL_STRING("wrong_password", wifiFailReasonKey(204));
  TEST_ASSERT_EQUAL_STRING("wrong_password", wifiFailReasonKey(14));
}

void test_not_found()
{
  TEST_ASSERT_EQUAL_STRING("not_found", wifiFailReasonKey(201));
}

void test_other()
{
  TEST_ASSERT_EQUAL_STRING("other", wifiFailReasonKey(8)); // leaving the old network
  TEST_ASSERT_EQUAL_STRING("other", wifiFailReasonKey(200));
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_no_reason_is_empty);
  RUN_TEST(test_wrong_password);
  RUN_TEST(test_not_found);
  RUN_TEST(test_other);
  return UNITY_END();
}
