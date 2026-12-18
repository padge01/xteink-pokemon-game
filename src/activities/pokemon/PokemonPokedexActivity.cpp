#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonPokedexActivity.h"

#include <I18n.h>

#include <algorithm>
namespace pokemon {
void PokemonPokedexActivity::move(int delta) {
  if (card) {
    // The open card is caught, so this always stops.
    do PokemonScreen::move(delta);
    while (!isSpeciesMarked(state.caught, species()));
    return;
  }
  // A page jump stops at either end before wrapping.
  const int target = std::max(0, std::min(selected + delta, count() - 1));
  if (target == selected)
    selected = delta > 0 ? 0 : count() - 1;
  else
    selected = target;
}
void PokemonPokedexActivity::back() {
  if (!card) return finish();
  card = false;
}
void PokemonPokedexActivity::choose() { card = !card && isSpeciesMarked(state.caught, species()); }
void PokemonPokedexActivity::caughtMark(int x, int y) {
  renderer.fillRoundedRect(x, y, 18, 18, 9, Color::Black);
  renderer.fillRoundedRect(x + 2, y + 2, 14, 14, 7, Color::White);
  renderer.fillRect(x + 2, y + 8, 14, 2);
  renderer.fillRect(x + 6, y + 6, 6, 6);
  renderer.fillRect(x + 8, y + 8, 2, 2, false);
}
void PokemonPokedexActivity::paint() {
  if (card) {
    if (ui.art.card(renderer, species(), Rect{0, 0, ui.w, ui.h})) return;
    renderer.clearScreen();
  }
  char line[40];
  snprintf(line, sizeof(line), tr(STR_POKEMON_DEX_FORMAT), markedCount(state.caught));
  ui.header(line);
  if (card) {
    ui.center(ui.dialogue(128, nullptr, false) + 56, tr(STR_POKEMON_ART_MISSING));
    ui.footer(nullptr, true);
    return;
  }
  const int start = selected / rows * rows;
  for (int i = start; i < std::min(count(), start + rows); ++i) {
    const int y = 74 + (i - start) * 46;
    const uint16_t id = i + 1;
    const bool caught = isSpeciesMarked(state.caught, id), seen = caught || isSpeciesMarked(state.seen, id);
    snprintf(line, sizeof(line), tr(STR_POKEMON_NUMBER_FORMAT), id);
    row(50, y, line, i == selected);
    if (seen) upper(line, sizeof(line), speciesData(id)->name);
    ui.text(170, y, seen ? line : tr(STR_POKEMON_UNSEEN), 2, Align::Left, ui.w - 270);
    if (caught)
      caughtMark(ui.w - 50, y - 1);
    else if (seen)
      ui.text(ui.w - 32, y, tr(STR_POKEMON_SEEN), 2, Align::Right, 64);
  }
  const int y = ui.dialogue(80, nullptr, false) + 32;
  snprintf(line, sizeof(line), tr(STR_POKEMON_SEEN_FORMAT), markedCount(state.seen));
  ui.text(48, y, line, 2, Align::Left, ui.w - 240);
  snprintf(line, sizeof(line), tr(STR_POKEMON_DEX_PAGE_FORMAT), 1 + start / rows, (count() + rows - 1) / rows);
  ui.text(ui.w - 48, y, line, 2, Align::Right, 128);
  ui.footer(isSpeciesMarked(state.caught, species()) ? tr(STR_SELECT) : nullptr, true);
}
}  // namespace pokemon
#endif
