#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonHooks.h"

#include <Logging.h>

namespace PokemonHooks {
void onReaderEnter(const char* path) { LOG_DBG("PKMN", "Reader entered: %s", path); }
void onReaderExit() { LOG_DBG("PKMN", "Reader exited"); }
// Called every main-loop iteration. Keep this silent until there is work to poll.
void onReaderPoll() {}
void onReaderPageTurn(bool forward) { LOG_DBG("PKMN", "Page turn: %s", forward ? "forward" : "back"); }
void onReaderFlush() { LOG_DBG("PKMN", "Reader flush"); }
void onBeforeSleep() { LOG_DBG("PKMN", "Preparing for sleep"); }

std::unique_ptr<Activity> createPokemonActivity(GfxRenderer&, MappedInputManager&) {
  LOG_DBG("PKMN", "Home entry selected");
  return nullptr;
}
}  // namespace PokemonHooks
#endif
