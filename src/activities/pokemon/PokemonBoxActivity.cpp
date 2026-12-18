#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonBoxActivity.h"

#include <I18n.h>

#include <algorithm>
namespace pokemon {
void PokemonBoxActivity::back() {
  if (box < 0) return finish();
  selected = box;
  box = -1;
}
void PokemonBoxActivity::choose() {
  if (!state.box.count) return;
  if (paused()) {
    notice = tr(STR_POKEMON_PAUSED);
    return;
  }
  if (box >= 0) {
    if (service.swapPartyWithBox(selected, box))
      back();
    else
      notice = tr(STR_POKEMON_UNAVAILABLE);
  } else if (state.party.count == PARTY_SIZE) {
    box = selected;
    selected = 0;
  } else if (service.withdraw(selected))
    selected = std::max(0, std::min(selected, int(state.box.count) - 1));
}
void PokemonBoxActivity::paint() {
  ui.header(tr(STR_POKEMON_PC));
  if (box >= 0) {
    partyList(selected);
    char line[48];
    snprintf(line, sizeof(line), tr(STR_POKEMON_SWAP_FORMAT), speciesData(state.box.members[box].speciesId)->name);
    ui.center(ui.dialogue(96, nullptr, false) + 40, line);
  } else if (!state.box.count)
    ui.center(ui.h / 2, tr(STR_POKEMON_EMPTY));
  else {
    constexpr int page = 8;
    const int start = selected / page * page;
    char line[48];
    for (int i = start; i < std::min(int(state.box.count), start + page); ++i) {
      const auto& p = state.box.members[i];
      const int y = 88 + (i - start) * 62;
      if (i == selected) ui.cursor(24, y);
      ui.art.drawScaled(renderer, pokemonSpeciesArtPath(p.speciesId, false, line, sizeof(line)),
                        Rect{50, y - 8, 40, 30});
      upper(line, sizeof(line), speciesData(p.speciesId)->name);
      ui.text(116, y, line, 2, Align::Left, ui.w - 240);
      level(ui.w - 32, y, p.level);
    }
    const int y = ui.dialogue(128, nullptr, false) + 56;
    row(70, y, state.party.count < PARTY_SIZE ? tr(STR_POKEMON_WITHDRAW) : tr(STR_POKEMON_SWAP), true, ui.w - 250);
    snprintf(line, sizeof(line), tr(STR_POKEMON_PAGE_FORMAT), 1 + start / page, (state.box.count + page - 1) / page);
    ui.text(ui.w - 48, y, line, 2, Align::Right, 88);
  }
  ui.footer(state.box.count ? tr(STR_SELECT) : nullptr, true);
}
}  // namespace pokemon
#endif
