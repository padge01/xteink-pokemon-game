#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonBagActivity.h"

#include <I18n.h>

#include <algorithm>
namespace pokemon {
void PokemonBagActivity::back() {
  if (item < 0) return finish();
  selected = std::max(0, std::min(item, items.size - 1));
  item = -1;
}
void PokemonBagActivity::choose() {
  if (!items.size) return;
  if (paused()) {
    notice = tr(STR_POKEMON_PAUSED);
    return;
  }
  if (item < 0) {
    if (itemData(items.ids[selected])->category == ItemCategory::Ball) {
      notice = tr(STR_POKEMON_IN_WILD);
      return;
    }
    item = selected;
    selected = 0;
    return;
  }
  const auto id = items.ids[item];
  const bool stone = itemData(id)->category == ItemCategory::Stone;
  if (!(stone ? service.evolvePokemon(selected, static_cast<EvolutionItem>(id))
              : service.heal(static_cast<BagItem>(id), selected))) {
    notice = tr(STR_POKEMON_NO_EFFECT);
    return;
  }
  items.load(state.bag, true, false);
  back();
}
void PokemonBagActivity::paint() {
  ui.header(tr(STR_POKEMON_ITEM));
  if (item >= 0) {
    partyList(selected);
    char line[48];
    snprintf(line, sizeof(line), tr(STR_POKEMON_USE_FORMAT), itemData(items.ids[item])->name);
    ui.center(ui.dialogue(96, nullptr, false) + 40, line);
  } else if (!items.size)
    ui.center(ui.h / 2, tr(STR_POKEMON_EMPTY));
  else {
    const int start = selected / 9 * 9;
    for (int i = start; i < std::min(items.size, start + 9); ++i)
      itemRow(88 + (i - start) * 54, items.ids[i], i == selected);
    int top = ui.dialogue(128, nullptr, false);
    const auto id = items.ids[selected];
    const auto category = itemData(id)->category;
    if (category == ItemCategory::Stone) {
      char path[48];
      ui.art.drawScaled(renderer, pokemonItemArtPath(static_cast<EvolutionItem>(id), true, path, sizeof(path)),
                        Rect{46, top + 32, 64, 64});
    } else if (category == ItemCategory::Ball)
      ui.art.drawScaled(renderer, pokemonUiArtPath(UiArt::Ball), Rect{46, top + 32, 64, 64});
    ui.text(126, top + 56,
            category == ItemCategory::Ball    ? tr(STR_POKEMON_IN_WILD)
            : category == ItemCategory::Stone ? tr(STR_POKEMON_EVOLUTION)
                                              : tr(STR_POKEMON_MEDICINE),
            2, Align::Left, ui.w - 166);
  }
  ui.footer(items.size ? tr(STR_SELECT) : nullptr, items.size > 1 || item >= 0);
}
}  // namespace pokemon
#endif
