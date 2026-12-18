#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonHooks.h"

#include <Arduino.h>
#include <Logging.h>
#include <Memory.h>

#include "PokemonService.h"
#include "activities/pokemon/PokemonHubActivity.h"
#include "activities/pokemon/PokemonScreen.h"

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
bool onReaderFlush() { return pokemonService().onReaderFlush(millis()); }
bool onBeforeSleep() { return pokemonService().onBeforeSleep(millis()); }
bool flushIfDirty() { return pokemonService().flush(); }

bool tryRenderSleepCard(GfxRenderer& renderer) {
  if (!pokemon::PokemonStore::sleepCardEnabled()) return false;
  const auto* state = pokemonService().state();
  return state && state->starterSpeciesId && pokemon::drawSleepCard(renderer, *state);
}

std::unique_ptr<Activity> createPokemonActivity(GfxRenderer& renderer, MappedInputManager& input) {
  auto activity = makeUniqueNoThrow<PokemonHubActivity>(renderer, input);
  if (!activity) LOG_ERR("PKMN", "Cannot allocate hub (%zu bytes)", sizeof(PokemonHubActivity));
  return activity;
}
}  // namespace PokemonHooks
#endif
