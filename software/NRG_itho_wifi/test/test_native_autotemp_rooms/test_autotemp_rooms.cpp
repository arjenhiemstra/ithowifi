// Native unit tests for the Autotemp room overview (main/ithodevice/autotemp_rooms.h).
// The replies are real ones from an Autotemp (product version 22, list version 4, master + sub 1).

#include <unity.h>
#include <cstdint>
#include <cstring>

#include "../../main/ithodevice/autotemp_rooms.h"

void setUp() {}
void tearDown() {}

// Room configuration reply: 8 rooms (asked for 12), rooms A..F in use
static const uint8_t ROOMS[]{
    0x00, 0x00, 0x00,
    0x00, 0x10, 0x00, 0x00, 0x00, 0x00, // A: master 5
    0x00, 0x0F, 0x00, 0x00, 0x00, 0x00, // B: master 1-4
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, // C: sub 1 valve 1
    0x00, 0x00, 0x00, 0x02, 0x00, 0x00, // D: sub 1 valve 2
    0x00, 0x00, 0x00, 0x08, 0x00, 0x00, // E: sub 1 valve 4
    0x00, 0x00, 0x00, 0x30, 0x00, 0x00, // F: sub 1 valves 5+6
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // G
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00};// H

// Valves fitted reply: master 1-5, sub 1 1-6, no sub 2
static const uint8_t FITTED[]{0x01, 0x00, 0x00, 0x00, 0x1F, 0x00, 0x3F, 0x00, 0x00};

void test_decode_real_room_config()
{
  uint16_t start = 99;
  std::vector<atrooms::RoomConfig> rooms;
  TEST_ASSERT_TRUE(atrooms::decodeRoomConfig(ROOMS, sizeof(ROOMS), start, rooms));
  TEST_ASSERT_EQUAL_UINT16(0, start);
  TEST_ASSERT_EQUAL_UINT32(8, rooms.size());
  TEST_ASSERT_EQUAL_HEX16(0x0010, rooms[0].mask[0]);
  TEST_ASSERT_EQUAL_HEX16(0x000F, rooms[1].mask[0]);
  TEST_ASSERT_EQUAL_HEX16(0x0001, rooms[2].mask[1]);
  TEST_ASSERT_EQUAL_HEX16(0x0030, rooms[5].mask[1]);
  TEST_ASSERT_TRUE(rooms[5].used());
  TEST_ASSERT_FALSE(rooms[6].used());
}

void test_decode_real_valves_fitted()
{
  uint16_t f[3]{};
  TEST_ASSERT_TRUE(atrooms::decodeValvesFitted(FITTED, sizeof(FITTED), f));
  TEST_ASSERT_EQUAL_HEX16(0x001F, f[0]);
  TEST_ASSERT_EQUAL_HEX16(0x003F, f[1]);
  TEST_ASSERT_EQUAL_HEX16(0x0000, f[2]);
}

void test_decode_rejects_bad_replies()
{
  uint16_t start;
  std::vector<atrooms::RoomConfig> rooms;
  uint8_t buf[sizeof(ROOMS)];
  memcpy(buf, ROOMS, sizeof(buf));
  buf[0] = 0x01; // wrong bank
  TEST_ASSERT_FALSE(atrooms::decodeRoomConfig(buf, sizeof(buf), start, rooms));
  TEST_ASSERT_FALSE(atrooms::decodeRoomConfig(ROOMS, sizeof(ROOMS) - 1, start, rooms)); // partial record
  TEST_ASSERT_FALSE(atrooms::decodeRoomConfig(ROOMS, 3, start, rooms));                  // header only
  TEST_ASSERT_FALSE(atrooms::decodeRoomConfig(nullptr, 9, start, rooms));
  memcpy(buf, ROOMS, sizeof(buf));
  buf[2] = 5; // starts at room F with 8 records: more than 12 rooms
  TEST_ASSERT_FALSE(atrooms::decodeRoomConfig(buf, sizeof(buf), start, rooms));

  uint16_t f[3];
  TEST_ASSERT_FALSE(atrooms::decodeValvesFitted(ROOMS, sizeof(ROOMS), f)); // bank 0, not 1
  TEST_ASSERT_FALSE(atrooms::decodeValvesFitted(FITTED, 8, f));            // too short
}

void test_analyse_real_installation()
{
  uint16_t start;
  std::vector<atrooms::RoomConfig> rooms;
  uint16_t f[3];
  atrooms::decodeRoomConfig(ROOMS, sizeof(ROOMS), start, rooms);
  atrooms::decodeValvesFitted(FITTED, sizeof(FITTED), f);
  const atrooms::Overview o = atrooms::analyse(rooms, f);

  TEST_ASSERT_EQUAL_UINT32(6, o.rooms.size());
  TEST_ASSERT_EQUAL_UINT8(5, o.rooms.back()); // F
  TEST_ASSERT_TRUE(o.distributorUsed[0]);
  TEST_ASSERT_TRUE(o.distributorUsed[1]);
  TEST_ASSERT_FALSE(o.distributorUsed[2]);
  TEST_ASSERT_EQUAL_HEX16(1u << 0, o.valve[0][4].rooms); // master 5 -> A
  TEST_ASSERT_EQUAL_HEX16(1u << 1, o.valve[0][0].rooms); // master 1 -> B
  TEST_ASSERT_EQUAL_HEX16(1u << 5, o.valve[1][5].rooms); // sub 1 valve 6 -> F
  // sub 1 valve 3: fitted, in no room (the bathroom) -> not a warning
  TEST_ASSERT_TRUE(o.valve[1][2].fitted);
  TEST_ASSERT_EQUAL_HEX16(0, o.valve[1][2].rooms);
  TEST_ASSERT_FALSE(o.valve[0][5].fitted);
  TEST_ASSERT_EQUAL_UINT32(0, o.warnings.size());
}

void test_analyse_warnings()
{
  std::vector<atrooms::RoomConfig> rooms(4);
  rooms[0].mask[0] = 0x0003; // A: master 1, 2
  rooms[1].mask[0] = 0x0002; // B: master 2 (also in A)
  // C empty, D used -> gap
  rooms[3].mask[0] = 0x0080; // D: master 8, not fitted
  const uint16_t fitted[3]{0x0007, 0, 0};
  const atrooms::Overview o = atrooms::analyse(rooms, fitted);
  TEST_ASSERT_EQUAL_UINT32(3, o.rooms.size());
  TEST_ASSERT_EQUAL_UINT32(3, o.warnings.size());
  TEST_ASSERT_EQUAL_STRING("Room C has no valves, but later rooms do", o.warnings[0].c_str());
  TEST_ASSERT_EQUAL_STRING("Room D uses valve 8 on distributor 1 (master), which is not fitted", o.warnings[1].c_str());
  TEST_ASSERT_EQUAL_STRING("valve 2 on distributor 1 (master) belongs to rooms A B", o.warnings[2].c_str());
}

void test_analyse_without_fitted_valves()
{
  std::vector<atrooms::RoomConfig> rooms(1);
  rooms[0].mask[2] = 0x0800; // A: sub 2 valve 12
  const atrooms::Overview o = atrooms::analyse(rooms, nullptr);
  TEST_ASSERT_TRUE(o.valve[2][11].fitted);
  TEST_ASSERT_TRUE(o.distributorUsed[2]);
  TEST_ASSERT_FALSE(o.distributorUsed[0]);
  TEST_ASSERT_EQUAL_UINT32(0, o.warnings.size());
}

void test_full_system_twelve_rooms()
{
  // 12 rooms over 3 distributors; room L uses valves on sub 1 and sub 2
  uint8_t reply[3 + 12 * 6]{};
  const uint16_t masks[12][3]{
      {0x0003, 0, 0}, {0x000C, 0, 0}, {0x0030, 0, 0}, {0x00C0, 0, 0}, {0x0300, 0, 0}, {0x0C00, 0, 0},
      {0, 0x0007, 0}, {0, 0x0038, 0}, {0, 0x01C0, 0}, {0, 0, 0x003F}, {0, 0, 0x0FC0}, {0, 0x0E00, 0}};
  for (int r = 0; r < 12; r++)
    for (int d = 0; d < 3; d++)
    {
      reply[3 + r * 6 + 2 * d] = masks[r][d] >> 8;
      reply[3 + r * 6 + 2 * d + 1] = masks[r][d] & 0xFF;
    }
  uint16_t start;
  std::vector<atrooms::RoomConfig> rooms;
  TEST_ASSERT_TRUE(atrooms::decodeRoomConfig(reply, sizeof(reply), start, rooms));
  TEST_ASSERT_EQUAL_UINT32(12, rooms.size());
  rooms[11].mask[2] = 0x0001;   // room L: sub 1 valves 10-12 and sub 2 valve 1 (also in room J)
  const uint16_t fitted[3]{0x0FFF, 0x0FFF, 0x0FFF};
  const atrooms::Overview o = atrooms::analyse(rooms, fitted);
  TEST_ASSERT_EQUAL_UINT32(12, o.rooms.size());
  TEST_ASSERT_EQUAL_UINT8(11, o.rooms.back());
  for (int d = 0; d < 3; d++)
    TEST_ASSERT_TRUE(o.distributorUsed[d]);
  TEST_ASSERT_EQUAL_HEX16(1u << 11, o.valve[1][11].rooms);              // sub 1 valve 12 -> L
  TEST_ASSERT_EQUAL_HEX16((1u << 9) | (1u << 11), o.valve[2][0].rooms); // sub 2 valve 1 -> J and L
  TEST_ASSERT_EQUAL_UINT32(1, o.warnings.size());
  TEST_ASSERT_EQUAL_STRING("valve 1 on distributor 3 (sub 2) belongs to rooms J L", o.warnings[0].c_str());
}

void test_unknown_valve_bit_is_reported()
{
  std::vector<atrooms::RoomConfig> rooms(1);
  rooms[0].mask[0] = 0x1001; // valve 1 and a 13th valve that does not exist
  const uint16_t fitted[3]{0x0001, 0, 0};
  const atrooms::Overview o = atrooms::analyse(rooms, fitted);
  TEST_ASSERT_EQUAL_UINT32(1, o.warnings.size());
  TEST_ASSERT_EQUAL_STRING("Room A has an unknown valve bit on distributor 1", o.warnings[0].c_str());
}

void test_names()
{
  TEST_ASSERT_EQUAL_CHAR('A', atrooms::roomLetter(0));
  TEST_ASSERT_EQUAL_CHAR('L', atrooms::roomLetter(11));
  TEST_ASSERT_EQUAL_CHAR('?', atrooms::roomLetter(12));
  TEST_ASSERT_EQUAL_STRING("sub 1", atrooms::distributorName(1));
  TEST_ASSERT_NULL(atrooms::distributorName(3));
}

int main(int argc, char **argv)
{
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_decode_real_room_config);
  RUN_TEST(test_decode_real_valves_fitted);
  RUN_TEST(test_decode_rejects_bad_replies);
  RUN_TEST(test_analyse_real_installation);
  RUN_TEST(test_analyse_warnings);
  RUN_TEST(test_analyse_without_fitted_valves);
  RUN_TEST(test_full_system_twelve_rooms);
  RUN_TEST(test_unknown_valve_bit_is_reported);
  RUN_TEST(test_names);
  return UNITY_END();
}
