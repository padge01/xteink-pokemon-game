#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonTracker.h"

#include <algorithm>

namespace pokemon {
void PokemonTracker::beginSession(uint32_t nowMs) {
  if (open_) return;
  lastMs_ = nowMs;
  remainingMs_ = INITIAL_WINDOW_MS;
  open_ = true;
}

uint8_t PokemonTracker::poll(uint32_t nowMs) {
  if (!open_) return 0;
  const uint32_t elapsed = nowMs - lastMs_;
  if (elapsed > INT32_MAX) return 0;  // Stale event, including a page turn delivered after a newer poll.
  lastMs_ = nowMs;
  const auto active = std::min(elapsed, remainingMs_);
  remainingMs_ -= active;
  partialMs_ += active;
  const auto minutes = partialMs_ / 60000;
  partialMs_ %= 60000;
  return minutes;
}

uint8_t PokemonTracker::pageTurn(uint32_t nowMs) {
  auto minutes = poll(nowMs);
  if (open_ && nowMs == lastMs_ && remainingMs_ <= ACTIVE_WINDOW_MS - DEBOUNCE_MS) remainingMs_ = ACTIVE_WINDOW_MS;
  return minutes;
}

uint8_t PokemonTracker::endSession(uint32_t nowMs) {
  auto minutes = poll(nowMs);
  remainingMs_ = 0;
  open_ = false;
  // Carry verified fractions across books. Sleeping never extends a window.
  return minutes;
}
}  // namespace pokemon
#endif
