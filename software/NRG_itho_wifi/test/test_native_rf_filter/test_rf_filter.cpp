// Native unit tests for the RF 10D0 filter status helpers (main/cc1101/rf_filter_status.h).
// RP_DUE is a real reply of an Orcon unit captured 2026-12-12; the others are built
// from the same layout to cover the remaining cases.

#include <unity.h>
#include <cstdint>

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

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_decode_filter_due);
  RUN_TEST(test_decode_percent_half_steps);
  RUN_TEST(test_decode_not_available);
  RUN_TEST(test_decode_rejects_short_payloads);
  return UNITY_END();
}
