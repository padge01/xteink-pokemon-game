#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonHooks.h"

#include <Arduino.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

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

HomeSnapshot homeSnapshot() {
  HomeSnapshot snap{};
  auto& svc = pokemonService();
  const uint16_t pending = svc.pendingEventCount();
  const auto* s = svc.state();
  if (!s || !s->starterSpeciesId || !s->party.count) return snap;
  const auto& lead = s->party.members[0];
  const auto* sp = pokemon::speciesData(lead.speciesId);
  const auto* area = pokemon::kantoArea(s->map.area);
  snap.speciesId = lead.speciesId;
  snap.level = lead.level;
  snap.badges = std::min<uint8_t>(s->battleProgress, pokemon::GYM_TOWN_COUNT);
  snap.caught = static_cast<uint8_t>(pokemon::markedCount(s->caught));
  snap.pendingCount = pending;
  snap.steps = s->map.steps;
  snap.stepsToNext = area ? area->stepsToNext : 0;
  std::snprintf(snap.displayName, sizeof(snap.displayName), "%s",
                lead.nickname[0] ? lead.nickname : (sp ? sp->name : "???"));
  std::snprintf(snap.areaName, sizeof(snap.areaName), "%s", area ? area->name : "");
  return snap;
}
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
