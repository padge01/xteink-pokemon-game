#pragma once

#include <cstdint>

#include "activities/Activity.h"

namespace PokemonHooks {
#if defined(CROSSINK_ENABLE_POKEMON)
uint16_t pendingEventCount();
// The reader owns the path. It is valid only for the duration of this call.
void onReaderEnter(const char* path);
void onReaderExit();
void onReaderPoll();
void onReaderPageTurn(bool forward);
void onReaderFlush();
void onBeforeSleep();
bool tryRenderSleepCard(GfxRenderer& renderer);
std::unique_ptr<Activity> createPokemonActivity(GfxRenderer& renderer, MappedInputManager& input);
#else
inline void onReaderEnter(const char*) {}
inline void onReaderExit() {}
inline void onReaderPoll() {}
inline void onReaderPageTurn(bool) {}
inline void onReaderFlush() {}
inline void onBeforeSleep() {}
inline std::unique_ptr<Activity> createPokemonActivity(GfxRenderer&, MappedInputManager&) { return nullptr; }
#endif
}  // namespace PokemonHooks
