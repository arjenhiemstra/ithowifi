// Native tests for the Orcon CO2 sensor frame helpers in IthoPacket.h, frames captured 2026-11-20 (VMS-15CM17 on an MVS-15)

#include <unity.h>
#include <cstdint>
#include <cstring>

#include "../../main/cc1101/IthoPacket.h"

void setUp(void) {}
void tearDown(void) {}

void test_22f3_buttons_decode_by_mode_byte(void)
{
  const uint8_t low[] = {0x00, 0x12, 0x3C, 0x01, 0x04, 0x04, 0x04};
  const uint8_t medium[] = {0x00, 0x52, 0x0D, 0x02, 0x04, 0x04, 0x04};
  const uint8_t high[] = {0x00, 0x12, 0x3C, 0x03, 0x04, 0x04, 0x04};
  const uint8_t away[] = {0x00, 0x52, 0x0C, 0x00, 0x04, 0x04, 0x04};
  TEST_ASSERT_EQUAL(IthoLow, orconCO2TimerToCommand(low, 7));
  TEST_ASSERT_EQUAL(IthoMedium, orconCO2TimerToCommand(medium, 7));
  TEST_ASSERT_EQUAL(IthoHigh, orconCO2TimerToCommand(high, 7));
  TEST_ASSERT_EQUAL(IthoAway, orconCO2TimerToCommand(away, 7));
}

void test_22f3_other_lengths_and_modes_are_unknown(void)
{
  const uint8_t itho[] = {0x00, 0x00, 0x0A};                           // Itho RFT timer, 3 bytes
  const uint8_t orcon15rf[] = {0x00, 0x02, 0x0F, 0x03, 0x04, 0x00, 0x00}; // 15RF timer, mode byte 03
  const uint8_t badMode[] = {0x00, 0x12, 0x3C, 0x05, 0x04, 0x04, 0x04};
  TEST_ASSERT_EQUAL(IthoUnknown, orconCO2TimerToCommand(itho, 3));
  TEST_ASSERT_EQUAL(IthoHigh, orconCO2TimerToCommand(orcon15rf, 7)); // same mode byte position
  TEST_ASSERT_EQUAL(IthoUnknown, orconCO2TimerToCommand(badMode, 7));
}

void test_command_tables_match_capture(void)
{
  // sensor to fan, payload after opcode and length
  const uint8_t low[] = {0x22, 0xF3, 0x07, 0x00, 0x12, 0x3C, 0x01, 0x04, 0x04, 0x04};
  TEST_ASSERT_EQUAL_MEMORY(low, orconCO2MessageButton1CommandBytes, sizeof(low));
  const uint8_t away[] = {0x22, 0xF3, 0x07, 0x00, 0x52, 0x0C, 0x00, 0x04, 0x04, 0x04};
  TEST_ASSERT_EQUAL_MEMORY(away, orconCO2MessageAwayCommandBytes, sizeof(away));
  const uint8_t autoCmd[] = {0x22, 0xF1, 0x03, 0x00, 0x04, 0x04};
  TEST_ASSERT_EQUAL_MEMORY(autoCmd, orconMessageAutoCommandBytes, sizeof(autoCmd));
}

void test_join_offer_layout(void)
{
  // 1FC9 036: 00 31E0 id | 01 31E0 id | 00 1298 id | 00 22F1 id | 67 10E0 id | 00 1FC9 id
  TEST_ASSERT_EQUAL_HEX8(0x1F, orconCO2MessageJoinCommandBytes[0]);
  TEST_ASSERT_EQUAL_HEX8(0xC9, orconCO2MessageJoinCommandBytes[1]);
  TEST_ASSERT_EQUAL_HEX8(0x24, orconCO2MessageJoinCommandBytes[2]);
  TEST_ASSERT_EQUAL(3 + 0x24, sizeof(orconCO2MessageJoinCommandBytes));
  const uint8_t classes[] = {0x00, 0x01, 0x00, 0x00, 0x67, 0x00};
  const uint16_t opcodes[] = {0x31E0, 0x31E0, 0x1298, 0x22F1, 0x10E0, 0x1FC9};
  for (int i = 0; i < 6; i++)
  {
    const uint8_t *b = &orconCO2MessageJoinCommandBytes[3 + i * 6];
    TEST_ASSERT_EQUAL_HEX8(classes[i], b[0]);
    TEST_ASSERT_EQUAL_HEX16(opcodes[i], (b[1] << 8) | b[2]);
    TEST_ASSERT_EQUAL_HEX8(0, b[3]); // id slots are filled at send time
  }
}

void test_device_info_payload(void)
{
  TEST_ASSERT_EQUAL(3 + 0x26, sizeof(orconCO2MessageDeviceInfoBytes));
  TEST_ASSERT_EQUAL_HEX8(0x67, orconCO2MessageDeviceInfoBytes[3 + 7]);
  TEST_ASSERT_EQUAL_MEMORY("VMS-15CM17", &orconCO2MessageDeviceInfoBytes[3 + 18], 10);
}

void test_fan_mode_names(void)
{
  TEST_ASSERT_EQUAL_STRING("away", orconFanModeName(0));
  TEST_ASSERT_EQUAL_STRING("low", orconFanModeName(1));
  TEST_ASSERT_EQUAL_STRING("medium", orconFanModeName(2));
  TEST_ASSERT_EQUAL_STRING("high", orconFanModeName(3));
  TEST_ASSERT_EQUAL_STRING("auto", orconFanModeName(4));
  TEST_ASSERT_EQUAL_STRING("unknown", orconFanModeName(9));
}

int main(int argc, char **argv)
{
  UNITY_BEGIN();
  RUN_TEST(test_22f3_buttons_decode_by_mode_byte);
  RUN_TEST(test_22f3_other_lengths_and_modes_are_unknown);
  RUN_TEST(test_command_tables_match_capture);
  RUN_TEST(test_join_offer_layout);
  RUN_TEST(test_device_info_payload);
  RUN_TEST(test_fan_mode_names);
  return UNITY_END();
}
