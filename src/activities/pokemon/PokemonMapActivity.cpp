#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonMapActivity.h"

#include <I18n.h>

#include <algorithm>

namespace pokemon {
void PokemonMapActivity::move(int delta) {
  const bool caveOpen = state.battleProgress >= CHAMPION_GYM_INDEX;
  do {
    PokemonScreen::move(delta);
  } while (selected == MAP_CERULEAN_CAVE && !caveOpen);
}

void PokemonMapActivity::choose() {
  if (selected == state.map.area || !mapAreaUnlocked(state.map, selected, state.battleProgress)) return;
  if (paused()) {
    notice = tr(STR_POKEMON_PAUSED);
    return;
  }
  if (state.gauntletRound) {
    notice = tr(STR_POKEMON_LEAGUE_FIRST);
    return;
  }
  if (!service.flyToArea(selected)) notice = tr(STR_POKEMON_UNAVAILABLE);
  selected = state.map.area;
}

void PokemonMapActivity::terrain() {
  constexpr int scale = 3;
  const auto art = kantoMapArt();
  const int left = (ui.w - art.width * scale) / 2, top = (ui.h - art.height * scale) / 2 - 128;
  auto sx = [&](uint8_t mapX) { return left + (mapX * 8 / 5 + 4) * scale; };
  auto sy = [&](uint8_t mapY) { return top + (mapY * 8 / 5 + 4) * scale; };
  auto drawOrthogonal = [&](int x0, int y0, int x1, int y1, int halfWidth, bool black) {
    auto seg = [&](int ax, int ay, int bx, int by) {
      const int rx = std::min(ax, bx) - halfWidth;
      const int ry = std::min(ay, by) - halfWidth;
      const int rw = std::abs(bx - ax) + halfWidth * 2 + 1;
      const int rh = std::abs(by - ay) + halfWidth * 2 + 1;
      renderer.fillRect(rx, ry, rw, rh, black);
    };
    if (x0 == x1 || y0 == y1) {
      seg(x0, y0, x1, y1);
    } else {
      seg(x0, y0, x1, y0);
      seg(x1, y0, x1, y1);
    }
  };

  for (int y = 0; y < art.height; ++y) {
    const auto* bits = art.bits + y * (art.width / 8);
    for (int x = 0; x < art.width; ++x) {
      if (bits[x / 8] & (128 >> (x % 8))) renderer.fillRect(left + x * scale, top + y * scale, scale, scale, true);
    }
  }
  ui.text(left + 18, top + 15, tr(STR_POKEMON_KANTO), 3);

  // Black-cased white road ribbons on all visited path segments (0 .. highestUnlockedArea).
  const uint8_t frontier = state.map.highestUnlockedArea;
  const bool caveOpen = state.battleProgress >= CHAMPION_GYM_INDEX;
  for (int pass = 0; pass < 2; ++pass) {
    const bool black = pass == 0;
    const int hw = black ? 4 : 1;
    for (uint8_t i = 0; i < frontier && i < MAP_INDIGO_PLATEAU; ++i) {
      const auto* a = kantoArea(i);
      const auto* b = kantoArea(i + 1);
      if (a && b) drawOrthogonal(sx(a->mapX), sy(a->mapY), sx(b->mapX), sy(b->mapY), hw, black);
    }
    if (caveOpen) {
      const auto* cer = kantoArea(8);
      const auto* cave = kantoArea(MAP_CERULEAN_CAVE);
      if (cer && cave) drawOrthogonal(sx(cer->mapX), sy(cer->mapY), sx(cave->mapX), sy(cave->mapY), hw, black);
    }
  }

  // Bold double-framed filled squares (11x11) for visited towns.
  for (uint8_t i = 0; i <= MAP_INDIGO_PLATEAU; ++i) {
    const auto* a = kantoArea(i);
    if (!a || !a->isTown || i > frontier) continue;
    const int cx = sx(a->mapX), cy = sy(a->mapY);
    renderer.fillRect(cx - 8, cy - 8, 17, 17, false);
    renderer.drawRect(cx - 6, cy - 6, 13, 13, 2, true);
    renderer.fillRect(cx - 3, cy - 3, 7, 7, true);
  }

  // Current player position: crisp black diamond with white center pixel.
  const auto& here = *kantoArea(state.map.area);
  const int hx = sx(here.mapX), hy = sy(here.mapY);
  for (int d = -9; d <= 9; ++d) {
    const int half = 9 - std::abs(d);
    renderer.fillRect(hx - half - 1, hy + d, half * 2 + 3, 1, false);
  }
  for (int d = -7; d <= 7; ++d) {
    const int half = 7 - std::abs(d);
    renderer.fillRect(hx - half, hy + d, half * 2 + 1, 1, true);
  }
  renderer.fillRect(hx - 1, hy - 1, 3, 3, false);

  // Clean corner-bracket reticle around the selected area.
  const auto& target = *kantoArea(selected);
  const int tx = sx(target.mapX), ty = sy(target.mapY);
  const int r = 14, arm = 6;
  for (int cornerX : {-1, 1}) {
    for (int cornerY : {-1, 1}) {
      const int bx = tx + cornerX * r;
      const int by = ty + cornerY * r;
      const int xStart = cornerX < 0 ? bx : bx - arm;
      const int yStart = cornerY < 0 ? by : by - arm;
      renderer.fillRect(xStart - 1, by - 2, arm + 3, 5, false);
      renderer.fillRect(bx - 2, yStart - 1, 5, arm + 3, false);
      renderer.fillRect(xStart, by - 1, arm + 1, 3, true);
      renderer.fillRect(bx - 1, yStart, 3, arm + 1, true);
    }
  }
}

void PokemonMapActivity::paint() {
  ui.header(tr(STR_POKEMON_MAP));
  terrain();
  const auto& area = *kantoArea(selected);
  int y = ui.dialogue(208, nullptr, false);
  const bool unlocked = mapAreaUnlocked(state.map, selected, state.battleProgress);
  const bool fly = unlocked && selected != state.map.area;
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
  if (selected == state.map.area)
    ui.text(48, y + 151, tr(STR_POKEMON_YOU_ARE_HERE), 2, Align::Left, ui.w - 96);
  else if (fly)
    row(78, y + 151, tr(STR_POKEMON_FLY_HERE), true, ui.w - 118);
  else
    ui.text(48, y + 151, tr(STR_POKEMON_NOT_VISITED), 2, Align::Left, ui.w - 96);
  ui.footer(fly ? tr(STR_POKEMON_FLY) : nullptr, true);
}
}  // namespace pokemon
#endif
