#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonMapActivity.h"

#include <I18n.h>
namespace pokemon {
void PokemonMapActivity::move(int delta) {
  do {
    PokemonScreen::move(delta);
  } while (!mapAreaUnlocked(state.map, selected, state.battleProgress));
}
void PokemonMapActivity::choose() {
  if (paused()) {
    notice = tr(STR_POKEMON_PAUSED);
    return;
  }
  if (state.gauntletRound) {
    notice = tr(STR_POKEMON_LEAGUE_FIRST);
    return;
  }
  const auto& area = *kantoArea(state.map.area);
  if (selected == state.map.area && area.isTown && partyNeedsRest(state.party)) {
    notice = service.restInTown() ? tr(STR_POKEMON_PARTY_RESTED) : tr(STR_POKEMON_UNAVAILABLE);
    return;
  }
  bool ok = selected != state.map.area                           ? service.flyToArea(selected)
            : selected == MAP_CERULEAN_CAVE && state.map.camping ? service.flyToArea(state.map.highestUnlockedArea)
                                                                 : service.toggleCamp();
  if (!ok) notice = tr(STR_POKEMON_UNAVAILABLE);
  selected = state.map.area;
}
void PokemonMapActivity::terrain() {
  constexpr int scale = 3;
  const auto art = kantoMapArt();
  const int left = (ui.w - art.width * scale) / 2, top = (ui.h - art.height * scale) / 2 - 128;
  auto ink = [&](int x, int y, int width, int height, bool black = true) {
    renderer.fillRect(left + x * scale, top + y * scale, width * scale, height * scale, black);
  };
  for (int y = 0; y < art.height; ++y) {
    const auto* bits = art.bits + y * (art.width / 8);
    for (int x = 0; x < art.width; ++x)
      if (bits[x / 8] & (128 >> (x % 8))) ink(x, y, 1, 1);
  }
  ui.text(left + 18, top + 15, tr(STR_POKEMON_KANTO), 3);
  // Coordinates are in fifths of an 8-pixel tile, aligned to its center.
  const auto& here = *kantoArea(state.map.area);
  int x = here.mapX * 8 / 5 + 4, y = here.mapY * 8 / 5 + 4;
  ink(x - 3, y - 1, 6, 2);
  ink(x - 2, y - 2, 4, 4);
  ink(x - 1, y - 3, 2, 6);
  const auto& target = *kantoArea(selected);
  x = target.mapX * 8 / 5 + 4;
  y = target.mapY * 8 / 5 + 4;
  for (int side : {-1, 1}) {
    int tip = side < 0 ? x - 5 : x + 4;
    for (int i = 0; i < 5; ++i) ink(tip + i * side - 1, y - 2 - i, 3, 4 + 2 * i, false);
    for (int i = 0; i < 5; ++i) ink(tip + i * side, y - 1 - i, 1, 2 + 2 * i);
  }
}
void PokemonMapActivity::paint() {
  ui.header(tr(STR_POKEMON_MAP));
  terrain();
  const auto& area = *kantoArea(selected);
  int y = ui.dialogue(208, nullptr, false);
  const bool fly = selected != state.map.area;
  const bool canRest = !fly && area.isTown && !state.gauntletRound && partyNeedsRest(state.party);
  const bool resetsSteps = fly && state.map.steps > 0;
  char line[64];
  upper(line, sizeof(line), area.name);
  ui.text(48, y + (resetsSteps ? 28 : 36), line, 3, Align::Left, ui.w - 96);
  if (area.isTown)
    snprintf(line, sizeof(line), tr(STR_POKEMON_TOWN_FORMAT),
             area.gymIndex == MAP_LEAGUE_GYM_INDEX ? tr(STR_POKEMON_LEAGUE)
             : area.gymIndex                       ? tr(STR_POKEMON_GYM)
                                                   : tr(STR_POKEMON_CENTER));
  else {
    int caught = 0;
    for (const auto& entry : kantoWildPool(selected)) caught += isSpeciesMarked(state.caught, entry.speciesId);
    snprintf(line, sizeof(line), tr(STR_POKEMON_AREA_FORMAT), area.minLevel, area.maxLevel, caught, area.wildCount);
  }
  ui.text(48, y + (resetsSteps ? 76 : 90), line, 2, Align::Left, ui.w - 96);
  if (resetsSteps) ui.text(48, y + 110, tr(STR_POKEMON_RESETS_STEPS), 2, Align::Left, ui.w - 96);
  row(78, y + 151,
      fly                 ? tr(STR_POKEMON_FLY_HERE)
      : canRest           ? tr(STR_POKEMON_REST_PARTY)
      : state.map.camping ? tr(STR_POKEMON_WALK)
                          : tr(STR_POKEMON_CAMP_HERE),
      true, ui.w - 118);
  ui.footer(fly ? tr(STR_POKEMON_FLY) : tr(STR_SELECT), true);
}
}  // namespace pokemon
#endif
