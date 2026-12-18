#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonHooks.h"

#include <Arduino.h>
#include <Logging.h>
#include <Memory.h>

#include "PokemonService.h"
#include "activities/pokemon/PokemonArtCheckActivity.h"

namespace pokemon {
PokemonService& pokemonService() {
  static PokemonService service(millis());
  return service;
}
}  // namespace pokemon

namespace PokemonHooks {
using pokemon::pokemonService;
uint16_t pendingEventCount() { return pokemonService().pendingEventCount(); }
void onReaderEnter(const char*) { pokemonService().onReaderEnter(millis()); }
void onReaderExit() { pokemonService().onReaderExit(millis()); }
void onReaderPoll() { pokemonService().onReaderPoll(millis()); }
void onReaderPageTurn(bool) { pokemonService().onReaderPageTurn(millis()); }
void onReaderFlush() { pokemonService().onReaderFlush(millis()); }
void onBeforeSleep() { pokemonService().onBeforeSleep(millis()); }

std::unique_ptr<Activity> createPokemonActivity(GfxRenderer& renderer, MappedInputManager& input) {
  auto activity = makeUniqueNoThrow<PokemonArtCheckActivity>(renderer, input);
  if (!activity) LOG_ERR("PKMN", "Cannot allocate art check (%zu bytes)", sizeof(PokemonArtCheckActivity));
  return activity;
}
}  // namespace PokemonHooks
#endif
