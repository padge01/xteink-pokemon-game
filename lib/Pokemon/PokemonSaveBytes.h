#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

#include "PokemonState.h"

namespace pokemon::save {
inline uint16_t read16(const uint8_t* p) { return p[0] | uint16_t(p[1]) << 8; }
inline uint32_t read32(const uint8_t* p) { return read16(p) | uint32_t(read16(p + 2)) << 16; }

inline void write32(uint8_t* p, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) p[i] = value >> (8 * i);
}

// IEEE CRC-32. A finalized checksum can be continued across the header CRC field.
inline uint32_t crc32(const uint8_t* bytes, size_t count, uint32_t previous = 0) {
  uint32_t crc = ~previous;
  while (count--) {
    crc ^= *bytes++;
    for (unsigned i = 0; i < 8; ++i) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320U : 0);
  }
  return ~crc;
}

inline void reset(PokemonState& state) {
  // In-place construction in caller storage avoids a large stack assignment temporary.
  ::new (static_cast<void*>(&state)) PokemonState{};
}
}  // namespace pokemon::save
