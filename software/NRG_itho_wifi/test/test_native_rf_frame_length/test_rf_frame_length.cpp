// Native unit tests for rf_frame_length.h: the length of an RF frame (newer RF protocol), known from its first bytes,
// so readData() can stop at the end of the frame instead of reading MAX_RAW bytes.
//
// Frames are encoded with the same nibble -> 10-bit group table as IthoCC1101::messageEncode and fed to
// rawBytesNeeded() byte by byte, the way the FIFO read loop sees them.

#include <unity.h>
#include <cstdint>
#include <cstring>
#include <vector>

#include "../../main/cc1101/rf_frame_length.h"

using rfframe::rawBytesFor;
using rfframe::rawBytesNeeded;

void setUp(void) {}
void tearDown(void) {}

// --------------------------------------------------------------------------
// Encoder, same table as IthoCC1101::messageEncode (group [m0 ~m0 m1 ~m1 m2 ~m2 m3 ~m3 1 0])
// --------------------------------------------------------------------------
static uint16_t group(int m)
{
  int m0 = m & 1, m1 = (m >> 1) & 1, m2 = (m >> 2) & 1, m3 = (m >> 3) & 1;
  return (uint16_t)((m0 << 9) | ((m0 ^ 1) << 8) | (m1 << 7) | ((m1 ^ 1) << 6) | (m2 << 5) | ((m2 ^ 1) << 4) |
                    (m3 << 3) | ((m3 ^ 1) << 2) | (1 << 1));
}

static std::vector<uint8_t> encode(const std::vector<uint8_t> &decoded)
{
  std::vector<uint8_t> raw;
  uint64_t acc = 0;
  int accBits = 0;
  for (uint8_t b : decoded)
  {
    acc = (acc << 20) | ((uint32_t)group(b >> 4) << 10) | group(b & 0x0F);
    accBits += 20;
    while (accBits >= 8)
    {
      raw.push_back((uint8_t)((acc >> (accBits - 8)) & 0xFF));
      accBits -= 8;
    }
  }
  if (accBits > 0)
  {
    while (accBits < 8)
    {
      acc = (acc << 2) | 0x2;
      accBits += 2;
    }
    raw.push_back((uint8_t)((acc >> (accBits - 8)) & 0xFF));
  }
  // what follows on air: trailer and noise, as in the infinite length read
  for (int i = 0; i < 40; i++)
    raw.push_back(0xAA);
  return raw;
}

static uint32_t seed = 12345;
static uint8_t rnd() { return (uint8_t)((seed = seed * 1103515245u + 12345u) >> 16); }

static std::vector<uint8_t> frame(uint8_t header, uint8_t payloadLen)
{
  static const int addresses[4] = {3, 1, 2, 2};
  std::vector<uint8_t> f{header};
  int n = 3 * addresses[(header >> 2) & 3] + ((header >> 1) & 1) + (header & 1) + 2; // ids, params, opcode
  for (int i = 0; i < n; i++)
    f.push_back(rnd());
  f.push_back(payloadLen);
  for (int i = 0; i < payloadLen; i++)
    f.push_back(rnd());
  uint8_t sum = 0;
  for (uint8_t b : f)
    sum += b;
  f.push_back((uint8_t)(0 - sum));
  return f;
}

// The value the read loop settles on: feed the raw bytes one by one until rawBytesNeeded() answers
static size_t settle(const std::vector<uint8_t> &raw, size_t *answeredAt = nullptr)
{
  for (size_t have = 0; have <= raw.size(); have++)
  {
    size_t n = rawBytesNeeded(raw.data(), have);
    if (n != 0)
    {
      if (answeredAt)
        *answeredAt = have;
      return n;
    }
  }
  return 0;
}

// --------------------------------------------------------------------------
// Tests
// --------------------------------------------------------------------------

// Every header layout and payload length: the length covers the whole frame (checksum included),
// is no more than 2 bytes longer, and every decoded byte read back matches.
void test_all_layouts_and_lengths(void)
{
  for (int type = 0; type < 4; type++)
    for (int aa = 0; aa < 4; aa++)
      for (int pp = 0; pp < 4; pp++)
        for (int len = 0; len <= rfframe::MAX_PAYLOAD_LEN; len++)
        {
          uint8_t header = (uint8_t)(type << 4 | aa << 2 | pp);
          std::vector<uint8_t> f = frame(header, (uint8_t)len);
          std::vector<uint8_t> raw = encode(f);
          size_t n = settle(raw);
          size_t frameRaw = rawBytesFor(f.size());
          TEST_ASSERT_EQUAL_UINT32(frameRaw + rfframe::RAW_MARGIN, n);
          for (size_t k = 0; k < f.size(); k++)
            TEST_ASSERT_EQUAL_HEX8(f[k], rfframe::decodedByte(raw.data(), k));
        }
}

// The answer comes as soon as the length byte is in, not later (the read loop must not overrun)
void test_answer_as_soon_as_length_byte_is_in(void)
{
  std::vector<uint8_t> f = frame(0x18, 8); // I, addr0 + addr2: length byte is decoded byte 9
  std::vector<uint8_t> raw = encode(f);
  size_t at = 0;
  settle(raw, &at);
  TEST_ASSERT_EQUAL_UINT32(rawBytesFor(10), at);
  TEST_ASSERT_EQUAL_UINT32(0, rawBytesNeeded(raw.data(), at - 1));
}

// Real frame seen on air: Orcon remote 31E0, I, addr0 + addr2, 8 byte payload = 19 decoded bytes, 48 raw
void test_real_31E0_frame(void)
{
  std::vector<uint8_t> f{0x18, 0x94, 0x36, 0x2D, 0x94, 0x36, 0x2D, 0x31, 0xE0, 0x08,
                         0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x1E, 0x00};
  uint8_t sum = 0;
  for (uint8_t b : f)
    sum += b;
  f.push_back((uint8_t)(0 - sum));
  TEST_ASSERT_EQUAL_UINT32(19, f.size());
  TEST_ASSERT_EQUAL_UINT32(48 + rfframe::RAW_MARGIN, settle(encode(f)));
  TEST_ASSERT_TRUE(48 + rfframe::RAW_MARGIN < 162); // was a 162 byte (34 ms) read
}

// The longest frames need more than the 162 byte read buffer (MAX_RAW): readData() caps the length at its
// buffer size, so those are cut at MAX_RAW exactly as before this change. A frame with the longest
// header still fits (46 byte payload).
void test_long_frames_capped_by_caller(void)
{
  std::vector<uint8_t> longest = frame(0x00, rfframe::MAX_PAYLOAD_LEN); // 3 ids + both params + 64 payload
  TEST_ASSERT_TRUE(settle(encode(longest)) > 162);
  std::vector<uint8_t> f = frame(0x00, 46); // 64 decoded bytes = 160 raw + margin
  TEST_ASSERT_TRUE(settle(encode(f)) <= 162);
}

// A message type above RP (header >> 4 > 3) is rejected by parseMessage: stop at once
void test_invalid_type_stops_now(void)
{
  std::vector<uint8_t> f = frame(0x18, 4);
  f[0] = 0x58;
  std::vector<uint8_t> raw = encode(f);
  TEST_ASSERT_EQUAL_UINT32(rfframe::STOP_NOW, rawBytesNeeded(raw.data(), rawBytesFor(1)));
}

// A payload length above MAX_PAYLOAD is rejected by parseMessage: stop at once
void test_payload_too_long_stops_now(void)
{
  std::vector<uint8_t> f = frame(0x14, 4); // I, addr2 only: length byte is decoded byte 6
  f[6] = rfframe::MAX_PAYLOAD_LEN + 1;
  std::vector<uint8_t> raw = encode(f);
  TEST_ASSERT_EQUAL_UINT32(rfframe::STOP_NOW, settle(raw));
}

// Too few bytes or no buffer: not known yet
void test_not_known_yet(void)
{
  uint8_t raw[4]{0xAA, 0xAA, 0xAA, 0xAA};
  TEST_ASSERT_EQUAL_UINT32(0, rawBytesNeeded(raw, 0));
  TEST_ASSERT_EQUAL_UINT32(0, rawBytesNeeded(raw, 2));
  TEST_ASSERT_EQUAL_UINT32(0, rawBytesNeeded(nullptr, 100));
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_all_layouts_and_lengths);
  RUN_TEST(test_answer_as_soon_as_length_byte_is_in);
  RUN_TEST(test_real_31E0_frame);
  RUN_TEST(test_long_frames_capped_by_caller);
  RUN_TEST(test_invalid_type_stops_now);
  RUN_TEST(test_payload_too_long_stops_now);
  RUN_TEST(test_not_known_yet);
  return UNITY_END();
}
