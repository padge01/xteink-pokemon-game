#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonTrainerCardActivity.h"

#include <I18n.h>
#include <PokemonTrainers.h>

#include <algorithm>

namespace pokemon {
namespace {
const char* badgeName(int index) {
  switch (index) {
    case 0:
      return tr(STR_POKEMON_BADGE_BOULDER);
    case 1:
      return tr(STR_POKEMON_BADGE_CASCADE);
    case 2:
      return tr(STR_POKEMON_BADGE_THUNDER);
    case 3:
      return tr(STR_POKEMON_BADGE_RAINBOW);
    case 4:
      return tr(STR_POKEMON_BADGE_SOUL);
    case 5:
      return tr(STR_POKEMON_BADGE_MARSH);
    case 6:
      return tr(STR_POKEMON_BADGE_VOLCANO);
    default:
      return tr(STR_POKEMON_BADGE_EARTH);
  }
}

const char* nextGoalArea(uint8_t battleProgress) {
  const uint8_t targetGym = battleProgress < GYM_TOWN_COUNT ? battleProgress + 1 : MAP_LEAGUE_GYM_INDEX;
  for (uint8_t i = 0; i <= MAP_INDIGO_PLATEAU; ++i) {
    const auto* area = kantoArea(i);
    if (area && area->gymIndex == targetGym) return area->name;
  }
  return kantoArea(MAP_INDIGO_PLATEAU)->name;
}
}  // namespace

void PokemonTrainerCardActivity::drawBadgeFallback(int index, int x, int y) {
  // Crisp geometric 48x48 fallback emblem if /pokemon/ui/badges.bmp is absent.
  const int cx = x + 24, cy = y + 24;
  switch (index % 4) {
    case 0:
      renderer.drawRect(x + 8, y + 8, 32, 32, 3, true);
      renderer.fillRect(cx - 8, cy - 8, 16, 16);
      break;
    case 1:
      renderer.fillRoundedRect(x + 8, y + 8, 32, 32, 16, Color::Black);
      renderer.fillRoundedRect(x + 14, y + 14, 20, 20, 10, Color::White);
      renderer.fillRect(cx - 4, cy - 4, 8, 8);
      break;
    case 2:
      renderer.fillRect(cx - 6, y + 6, 12, 36);
      renderer.fillRect(x + 6, cy - 6, 36, 12);
      renderer.fillRect(cx - 4, cy - 4, 8, 8, false);
      break;
    default:
      for (int i = 0; i < 16; ++i) renderer.fillRect(cx - i, y + 8 + i, 2 * i + 1, 1);
      for (int i = 0; i < 16; ++i) renderer.fillRect(cx - (15 - i), y + 24 + i, 2 * (15 - i) + 1, 1);
      renderer.fillRect(cx - 4, cy - 4, 8, 8, false);
      break;
  }
}

void PokemonTrainerCardActivity::paint() {
  ui.header(tr(STR_POKEMON_TRAINER_CARD));
  const bool champion = state.battleProgress >= CHAMPION_GYM_INDEX;
  const unsigned badges = std::min<unsigned>(state.battleProgress, GYM_TOWN_COUNT);

  // Top box: Lead sprite + core trainer stats (zero spoilers).
  const int topBoxY = 56;
  const int topBoxH = 224;
  ui.box(Rect{16, topBoxY, ui.w - 32, topBoxH}, champion ? tr(STR_POKEMON_HALL_LABEL) : tr(STR_POKEMON_KANTO_LABEL));
  const auto& lead = state.party.members[0];
  if (!ui.art.drawScaled(renderer, pokemonUiArtPath(UiArt::Player), Rect{24, topBoxY + 28, 168, 168}))
    ui.art.front(renderer, lead.speciesId, Rect{24, topBoxY + 28, 168, 168}, 4);

  const int sx = ui.w < 500 ? 196 : 208;
  const int rx = ui.w - 34;
  char line[64];
  ui.text(sx, topBoxY + 42, tr(STR_POKEMON_POKEDEX), 2, Align::Left, 136);
  snprintf(line, sizeof(line), tr(STR_POKEMON_RATIO_FORMAT), markedCount(state.caught), 151);
  ui.text(rx, topBoxY + 42, line, 2, Align::Right, 130);

  const unsigned hours = state.readingMinutes / 60;
  const unsigned mins = state.readingMinutes % 60;
  ui.text(sx, topBoxY + 82, tr(STR_POKEMON_TIME_READ_LABEL), 2, Align::Left, 152);
  snprintf(line, sizeof(line), tr(STR_POKEMON_HOURS_MIN_FORMAT), hours, mins);
  ui.textTight(rx, topBoxY + 82, line, 2, Align::Right, 128);

  ui.text(sx, topBoxY + 122, tr(STR_POKEMON_TRAINERS_LABEL), 2, Align::Left, 144);
  snprintf(line, sizeof(line), tr(STR_POKEMON_RATIO_FORMAT), defeatedTrainerCount(state.defeatedTrainers),
           kantoTrainerCount());
  ui.text(rx, topBoxY + 122, line, 2, Align::Right, 112);

  ui.text(sx, topBoxY + 162, tr(STR_POKEMON_BADGES_SHORT_LABEL), 2, Align::Left, 136);
  snprintf(line, sizeof(line), tr(STR_POKEMON_RATIO_FORMAT), badges, 8);
  ui.text(rx, topBoxY + 162, line, 2, Align::Right, 96);

  // Bottom box: 2x4 grid of 8 Kanto Badge frames (24x24 scaled 2x = 48x48).
  const int gridTop = 296;
  const int gridH = 336;
  ui.box(Rect{16, gridTop, ui.w - 32, gridH}, tr(STR_POKEMON_BADGES_LABEL));
  const int cellW = (ui.w - 64) / 4;
  const int frameSize = 76;
  const char* badgesPath = pokemonUiArtPath(UiArt::Badges);
  for (int i = 0; i < GYM_TOWN_COUNT; ++i) {
    const int col = i % 4;
    const int rowIdx = i / 4;
    const int cx = 32 + col * cellW + cellW / 2;
    const int fx = cx - frameSize / 2;
    const int fy = gridTop + 34 + rowIdx * 144;
    const bool earned = i < static_cast<int>(badges);
    if (earned) {
      renderer.drawRect(fx, fy, frameSize, frameSize, 3, true);
      renderer.drawRect(fx + 5, fy + 5, frameSize - 10, frameSize - 10, 1, true);
      const int bx = cx - 24;
      const int by = fy + (frameSize - 48) / 2;
      if (!ui.art.drawTile(renderer, badgesPath, i, 24, bx, by, 2)) drawBadgeFallback(i, bx, by);
      ui.textTight(cx, fy + frameSize + 12, badgeName(i), 2, Align::Center, cellW - 2);
    } else {
      renderer.drawRect(fx, fy, frameSize, frameSize, 2, true);
      snprintf(line, sizeof(line), tr(STR_POKEMON_BADGE_NUM_FORMAT), i + 1);
      ui.text(cx, fy + frameSize / 2 - 12, line, 3, Align::Center, frameSize - 12);
    }
  }

  // Footer goal box.
  const int goalTop = ui.dialogue(80, nullptr, false);
  if (markedCount(state.caught) >= KANTO_SPECIES_COUNT) {
    ui.center(goalTop + 32, tr(STR_POKEMON_DIPLOMA));
  } else if (champion) {
    ui.center(goalTop + 32, tr(STR_POKEMON_CAVE_OPEN));
  } else {
    char upperName[40];
    upper(upperName, sizeof(upperName), nextGoalArea(state.battleProgress));
    snprintf(line, sizeof(line), tr(STR_POKEMON_NEXT_GOAL_FORMAT), upperName);
    ui.center(goalTop + 32, line);
  }
  ui.footer(nullptr, false);
}
}  // namespace pokemon
#endif
