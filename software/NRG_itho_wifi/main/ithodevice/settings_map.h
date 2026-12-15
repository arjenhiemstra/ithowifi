#pragma once

#include <stdint.h>

// Settings map of one firmware version: per setting the position of its label.
// One byte per setting; 255 ends the list, 254 means "next byte + 254".
namespace settingsmap
{
  inline constexpr uint8_t END = 255;
  inline constexpr uint8_t ESCAPE = 254;

  // number of settings in the map
  inline int length(const uint8_t *map)
  {
    int n = 0;
    for (; *map != END; map++, n++)
    {
      if (*map == ESCAPE)
        map++;
    }
    return n;
  }

  // label position of setting `index`, -1 when the map is shorter
  inline int label(const uint8_t *map, int index)
  {
    for (int n = 0; *map != END; map++, n++)
    {
      const bool escaped = (*map == ESCAPE);
      if (escaped)
        map++;
      if (n == index)
        return escaped ? ESCAPE + *map : *map;
    }
    return -1;
  }
}
