#pragma once

// Autotemp room overview: which room (thermostat A..L) controls which valves on which
// distributor. Pure functions (no Arduino dependencies), unit-tested natively.
//
// The Autotemp answers two read-only 0x4030 queries (message type 4):
//
//   Room configuration, data [0][0][0][12]. Reply data [0][index hi][index lo] followed by one
//   6-byte record per room, starting at room A:
//     [0..1] valve mask distributor 1 (master)   big-endian, bit k = valve k+1
//     [2..3] valve mask distributor 2 (sub 1)
//     [4..5] valve mask distributor 3 (sub 2)
//   A room with three empty masks is not in use. Older controllers answer with fewer records
//   than asked (8 instead of 12), so the number of rooms comes from the reply length.
//
//   Valves fitted, data [1][0][0][3]. Reply data [1][index hi][index lo] followed by one
//   big-endian 16-bit mask per distributor (bit k = valve k+1 is fitted).
//
// A fitted valve that is in no room is not linked to a thermostat; the Autotemp controls it
// itself (for example a bathroom).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace atrooms
{
  constexpr uint8_t ROOM_BANK = 0x00;
  constexpr uint8_t FITTED_BANK = 0x01;
  constexpr uint8_t MAX_ROOMS = 12;
  constexpr uint8_t DISTRIBUTORS = 3;
  constexpr uint8_t VALVES = 12;
  constexpr uint16_t VALVE_MASK = (1u << VALVES) - 1;
  constexpr size_t ROOM_RECORD_SIZE = 6;

  struct RoomConfig
  {
    uint16_t mask[DISTRIBUTORS]{};
    bool used() const { return (mask[0] | mask[1] | mask[2]) & VALVE_MASK; }
  };

  inline uint16_t be16(const uint8_t *p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }

  // Decodes a room configuration reply. On success `start` is the index of the first room in
  // the reply (0 = room A) and `out` holds the rooms in order. False when it is not a bank 0
  // reply, has no records, the length is not header + whole records, or it has more rooms
  // than an Autotemp can have.
  inline bool decodeRoomConfig(const uint8_t *p, size_t len, uint16_t &start, std::vector<RoomConfig> &out)
  {
    out.clear();
    if (!p || len < 3 + ROOM_RECORD_SIZE || (len - 3) % ROOM_RECORD_SIZE != 0 || p[0] != ROOM_BANK)
      return false;
    start = be16(p + 1);
    const size_t n = (len - 3) / ROOM_RECORD_SIZE;
    if (start + n > MAX_ROOMS)
      return false;
    for (size_t r = 0; r < n; r++)
    {
      RoomConfig c;
      for (uint8_t d = 0; d < DISTRIBUTORS; d++)
        c.mask[d] = be16(p + 3 + r * ROOM_RECORD_SIZE + 2 * d);
      out.push_back(c);
    }
    return true;
  }

  // Decodes a valves-fitted reply into one mask per distributor
  inline bool decodeValvesFitted(const uint8_t *p, size_t len, uint16_t out[DISTRIBUTORS])
  {
    if (!p || len < 3 + 2 * DISTRIBUTORS || p[0] != FITTED_BANK || be16(p + 1) != 0)
      return false;
    for (uint8_t d = 0; d < DISTRIBUTORS; d++)
      out[d] = be16(p + 3 + 2 * d);
    return true;
  }

  inline char roomLetter(uint8_t room) { return room < MAX_ROOMS ? static_cast<char>('A' + room) : '?'; }

  // Name of a distributor (0 = the master controller, 1 and 2 the sub controllers)
  inline const char *distributorName(uint8_t d)
  {
    static const char *const names[]{"master", "sub 1", "sub 2"};
    return d < DISTRIBUTORS ? names[d] : nullptr;
  }

  struct Overview
  {
    struct Valve
    {
      bool fitted = false;
      uint16_t rooms = 0; // bit r = room r uses this valve
    };
    Valve valve[DISTRIBUTORS][VALVES];
    std::vector<uint8_t> rooms; // indexes of the rooms in use
    bool distributorUsed[DISTRIBUTORS]{};
    std::vector<std::string> warnings;
  };

  inline std::string valveName(uint8_t d, uint8_t v)
  {
    return "valve " + std::to_string(v + 1) + " on distributor " + std::to_string(d + 1) + " (" + distributorName(d) + ")";
  }

  // Combines the room configuration and the fitted valves. fitted may be nullptr when the
  // fitted valves are not known; then every valve that is in a room counts as fitted.
  inline Overview analyse(const std::vector<RoomConfig> &rooms, const uint16_t *fitted)
  {
    Overview o;
    const size_t nRooms = rooms.size() < MAX_ROOMS ? rooms.size() : MAX_ROOMS;
    for (uint8_t d = 0; d < DISTRIBUTORS; d++)
      for (uint8_t v = 0; v < VALVES; v++)
        o.valve[d][v].fitted = fitted && ((fitted[d] >> v) & 1);

    int lastUsed = -1;
    for (size_t r = 0; r < nRooms; r++)
      if (rooms[r].used())
        lastUsed = static_cast<int>(r);

    for (size_t r = 0; r < nRooms; r++)
    {
      const RoomConfig &c = rooms[r];
      if (!c.used())
      {
        // An empty room between used rooms is unusual; say so
        if (static_cast<int>(r) < lastUsed)
          o.warnings.push_back(std::string("Room ") + roomLetter(r) + " has no valves, but later rooms do");
        continue;
      }
      o.rooms.push_back(static_cast<uint8_t>(r));
      for (uint8_t d = 0; d < DISTRIBUTORS; d++)
      {
        if (c.mask[d] & ~VALVE_MASK)
          o.warnings.push_back(std::string("Room ") + roomLetter(r) + " has an unknown valve bit on distributor " +
                               std::to_string(d + 1));
        for (uint8_t v = 0; v < VALVES; v++)
        {
          if (!((c.mask[d] >> v) & 1))
            continue;
          o.valve[d][v].rooms |= static_cast<uint16_t>(1u << r);
          if (fitted && !o.valve[d][v].fitted)
            o.warnings.push_back(std::string("Room ") + roomLetter(r) + " uses " + valveName(d, v) + ", which is not fitted");
          if (!fitted)
            o.valve[d][v].fitted = true;
        }
      }
    }

    for (uint8_t d = 0; d < DISTRIBUTORS; d++)
    {
      for (uint8_t v = 0; v < VALVES; v++)
      {
        const Overview::Valve &x = o.valve[d][v];
        if (x.fitted || x.rooms)
          o.distributorUsed[d] = true;
        if (x.rooms & (x.rooms - 1)) // more than one bit set
        {
          std::string w = valveName(d, v) + " belongs to rooms";
          for (uint8_t r = 0; r < MAX_ROOMS; r++)
            if ((x.rooms >> r) & 1)
              w += std::string(" ") + roomLetter(r);
          o.warnings.push_back(w);
        }
      }
    }
    return o;
  }
} // namespace atrooms
