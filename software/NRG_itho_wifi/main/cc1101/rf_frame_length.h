#pragma once
// Length of an RF frame (newer RF protocol) while it is still being received.
// The receive mode runs the CC1101 in infinite packet length mode, so the radio does not know where a frame ends.
// The first decoded bytes tell: header (address fields, param bits), opcode and the payload length byte, the same
// fields parseMessage() walks. readData() stops at rawBytesNeeded() instead of reading MAX_RAW bytes (about 34 ms),
// so the radio is listening again right after the frame and catches a frame that follows within a few ms.
// Encoding (see messageEncode/messageDecode): every decoded byte is 20 raw bits, two 10-bit groups of
// [d x d x d x d x b b], data bits at the even positions, first data bit = nibble bit 0.
// Dependency-free so the native unit tests can include it directly.

#include <cstddef>
#include <cstdint>

namespace rfframe
{

constexpr size_t RAW_MARGIN = 2;        // trailer and the last partial byte
constexpr size_t STOP_NOW = 1;          // invalid frame: parseMessage() rejects it anyway (error 1), stop reading
constexpr uint8_t MAX_PAYLOAD_LEN = 64; // keep equal to MAX_PAYLOAD (IthoPacket.h)

// 8 raw bits starting at bit offset 'bit' (MSB first)
inline uint8_t rawBits8(const uint8_t *raw, size_t bit)
{
  const size_t i = bit / 8;
  const unsigned s = bit % 8;
  const uint16_t w = static_cast<uint16_t>((raw[i] << 8) | (s ? raw[i + 1] : 0));
  return static_cast<uint8_t>((w >> (8 - s)) & 0xFF);
}

inline uint8_t nibbleOf(uint8_t c)
{
  return static_cast<uint8_t>(((c >> 7) & 1) | (((c >> 5) & 1) << 1) | (((c >> 3) & 1) << 2) | (((c >> 1) & 1) << 3));
}

// raw bytes that must be in before decoded byte k can be read
constexpr size_t rawBytesFor(size_t decodedBytes) { return (decodedBytes * 20 + 7) / 8; }

// decoded byte k; the caller checks that rawBytesFor(k + 1) bytes are in
inline uint8_t decodedByte(const uint8_t *raw, size_t k)
{
  const size_t bit = k * 20;
  return static_cast<uint8_t>((nibbleOf(rawBits8(raw, bit)) << 4) | nibbleOf(rawBits8(raw, bit + 10)));
}

// Raw bytes the frame needs, counted from the first byte after the sync word.
// 0: not known yet (read more). STOP_NOW: not a valid frame. Otherwise the total, margin included;
// the caller caps it at its buffer size.
inline size_t rawBytesNeeded(const uint8_t *raw, size_t have)
{
  if (raw == nullptr || have < rawBytesFor(1))
    return 0;
  const uint8_t header = decodedByte(raw, 0);
  if ((header >> 4) > 3) // message type RQ/I/W/RP only
    return STOP_NOW;
  static constexpr uint8_t addresses[4] = {3, 1, 2, 2}; // per AA bits, as parseMessage()
  const size_t lenIdx = 1 + 3u * addresses[(header >> 2) & 0x03] + ((header >> 1) & 1) + (header & 1) + 2;
  if (have < rawBytesFor(lenIdx + 1))
    return 0;
  const uint8_t len = decodedByte(raw, lenIdx);
  if (len > MAX_PAYLOAD_LEN)
    return STOP_NOW;
  const size_t decodedTotal = lenIdx + 1 + len + 1; // payload, checksum
  return rawBytesFor(decodedTotal) + RAW_MARGIN;
}

} // namespace rfframe
