#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonGymsActivity.h"

#include <I18n.h>
#include <Memory.h>

#include <algorithm>

#include "PokemonBattleActivity.h"

namespace pokemon {
int PokemonGymsActivity::next() const {
  const int local = kantoArea(state.map.area)->gymIndex;
  if (state.battleProgress == GYM_COUNT && local && local <= GYM_TOWN_COUNT) return local;
  if (state.battleProgress < GYM_TOWN_COUNT) return state.battleProgress + 1;
  return MAP_LEAGUE_GYM_INDEX + state.gauntletRound;
}
bool PokemonGymsActivity::canFight(int gym) const {
  return !paused() && gym == next() && kantoArea(state.map.area)->gymIndex == std::min(gym, int(MAP_LEAGUE_GYM_INDEX));
}
const char* PokemonGymsActivity::destination(int gym) const {
  if (gym >= MAP_LEAGUE_GYM_INDEX) return kantoArea(MAP_INDIGO_PLATEAU)->name;
  for (int i = 0; i < MAP_INDIGO_PLATEAU; ++i)
    if (kantoArea(i)->gymIndex == gym) return kantoArea(i)->name;
  return nullptr;
}
void PokemonGymsActivity::choose() {
  if (paused()) {
    notice = tr(STR_POKEMON_PAUSED);
    return;
  }
  if (!canFight(selected + 1)) {
    notice = tr(STR_POKEMON_NOT_HERE);
    return;
  }
  auto child =
      makeUniqueNoThrow<PokemonBattleActivity>(renderer, mappedInput, ui, state, BattleKind::League, selected + 1);
  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate %zu battle bytes", sizeof(PokemonBattleActivity));
    notice = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this](const ActivityResult&) {
    RenderLock lock(*this);
    if (paused() || !service.flush())
      finish();
    else
      selected = next() - 1;
  });
}
void PokemonGymsActivity::paint() {
  const bool rematch = state.battleProgress == GYM_COUNT;
  ui.header(rematch ? tr(STR_POKEMON_REMATCHES) : tr(STR_POKEMON_CHALLENGE));
  char line[48];
  for (int i = 1; i <= GYM_COUNT; ++i) {
    const int y = 74 + (i - 1) * 36 + (i > GYM_TOWN_COUNT ? 46 : 0);
    if (i == MAP_LEAGUE_GYM_INDEX) ui.text(26, y - 42, tr(STR_POKEMON_INDIGO));
    const auto& data = *gymData(i);
    upper(line, sizeof(line), data.leaderName);
    row(56, y, line, selected + 1 == i, 170);
    const bool league = i > GYM_TOWN_COUNT;
    const bool done = league ? i < MAP_LEAGUE_GYM_INDEX + state.gauntletRound : i <= state.battleProgress;
    const char* tag = canFight(i)   ? tr(STR_POKEMON_FIGHT)
                      : done        ? tr(STR_POKEMON_WON)
                      : i == next() ? tr(STR_POKEMON_NEXT_GYM)
                                    : tr(STR_POKEMON_LOCKED);
    if (rematch && !league && !canFight(i)) tag = tr(STR_POKEMON_REMATCH);
    if (rematch && league && state.map.area != MAP_INDIGO_PLATEAU) tag = tr(STR_POKEMON_PLATEAU);
    ui.text(ui.w - 132, y, tag, 2, Align::Right, 118);
    int high = 0;
    for (int j = 0; j < data.teamCount; ++j) high = std::max(high, int(gymTeamLevel(i, j, state.battleProgress)));
    level(ui.w - 28, y, high);
  }
  const int gym = selected + 1;
  const bool leagueWarn = gym == MAP_LEAGUE_GYM_INDEX && state.gauntletRound == 0;
  int top = ui.dialogue(128, nullptr, false);
  upper(line, sizeof(line), destination(gym));
  ui.center(top + (leagueWarn ? 22 : 32), line);
  if (gym <= GYM_TOWN_COUNT) {
    snprintf(line, sizeof(line), tr(STR_POKEMON_BADGE_FORMAT), gymData(gym)->badgeName,
             gym <= state.battleProgress ? tr(STR_POKEMON_EARNED) : tr(STR_POKEMON_NOT_EARNED));
    ui.center(top + 78, line);
  } else if (leagueWarn) {
    ui.center(top + 54, tr(STR_POKEMON_ELITE));
    ui.center(top + 86, tr(STR_POKEMON_LEAGUE_WARN));
  } else
    ui.center(top + 78, gym == CHAMPION_GYM_INDEX ? tr(STR_POKEMON_CHAMPION) : tr(STR_POKEMON_ELITE));
  ui.footer(canFight(gym) ? tr(STR_POKEMON_FIGHT) : nullptr, true);
}
}  // namespace pokemon
#endif
