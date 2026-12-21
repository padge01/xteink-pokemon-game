#pragma once
#include <cstdint>

namespace pokemon {
// All times are samples of the same wrapping millisecond clock. Drain the returned
// minutes into applyCreditedMinutes on each event, including the final endSession.
class PokemonTracker {
 public:
  static constexpr uint32_t INITIAL_WINDOW_MS = 120000;
  static constexpr uint32_t ACTIVE_WINDOW_MS = 300000;
  static constexpr uint32_t DEBOUNCE_MS = 1000;
  void beginSession(uint32_t nowMs);
  uint8_t pageTurn(uint32_t nowMs);
  uint8_t poll(uint32_t nowMs);
  uint8_t endSession(uint32_t nowMs);

 private:
  uint32_t lastMs_ = 0;
  uint32_t remainingMs_ = 0;
  uint32_t partialMs_ = 0;
  bool open_ = false;
};
}  // namespace pokemon
