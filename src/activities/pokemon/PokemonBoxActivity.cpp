#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonBoxActivity.h"

#include <I18n.h>

#include <algorithm>
namespace pokemon {
int PokemonBoxActivity::count() const {
  switch (view) {
    case View::List:
      return state.box.count;
    case View::Swap:
      return state.party.count;
    default:
      return 2;
  }
}
void PokemonBoxActivity::move(int delta) {
  if (view != View::List) return PokemonScreen::move(delta);
  const int n = count();
  if (!n) return;
  // A page jump stops at either end before wrapping.
  const int target = std::max(0, std::min(selected + delta, n - 1));
  if (target == selected)
    selected = delta > 0 ? 0 : n - 1;
  else
    selected = target;
}
void PokemonBoxActivity::list() {
  view = View::List;
  selected = std::max(0, std::min(box, int(state.box.count) - 1));
}
void PokemonBoxActivity::back() {
  switch (view) {
    case View::List:
      return finish();
    case View::Actions:
      return list();
    default:
      // Return to the row that opened this view.
      selected = view == View::Release;
      view = View::Actions;
  }
}
void PokemonBoxActivity::choose() {
  if (!state.box.count) return;
  if (paused()) {
    notice = tr(STR_POKEMON_PAUSED);
    return;
  }
  bool ok = false;
  switch (view) {
    case View::List:
      box = selected;
      return show(View::Actions);
    case View::Actions:
      if (selected) return show(View::Release);
      if (!room()) return show(View::Swap);
      ok = service.withdraw(box);
      break;
    case View::Release:
      if (!selected) return back();
      ok = service.releaseFromBox(box);
      break;
    case View::Swap:
      ok = service.swapPartyWithBox(selected, box);
      break;
  }
  if (ok)
    list();
  else
    notice = tr(STR_POKEMON_UNAVAILABLE);
}
void PokemonBoxActivity::paint() {
  ui.header(tr(STR_POKEMON_PC));
  char line[48], name[40];
  if (!state.box.count) {
    ui.center(ui.h / 2, tr(STR_POKEMON_EMPTY));
    ui.footer(nullptr, true);
    return;
  }
  if (view != View::List) displayName(name, sizeof(name), state.box.members[box]);
  switch (view) {
    case View::List: {
      const int start = selected / pageSize * pageSize;
      for (int i = start; i < std::min(int(state.box.count), start + pageSize); ++i) {
        const auto& p = state.box.members[i];
        const int y = 88 + (i - start) * 62;
        if (i == selected) ui.cursor(24, y);
        ui.art.drawScaled(renderer, pokemonSpeciesArtPath(p.speciesId, false, line, sizeof(line)),
                          Rect{50, y - 8, 40, 30});
        displayName(line, sizeof(line), p);
        ui.text(116, y, line, 2, Align::Left, ui.w - 240);
        level(ui.w - 32, y, p.level);
      }
      const int y = ui.dialogue(128, nullptr, false) + 56;
      ui.text(40, y, tr(STR_POKEMON_CHOOSE_PARTY), 2, Align::Left, ui.w - 168);
      snprintf(line, sizeof(line), tr(STR_POKEMON_PAGE_FORMAT), 1 + start / pageSize,
               (state.box.count + pageSize - 1) / pageSize);
      ui.text(ui.w - 40, y, line, 2, Align::Right, 88);
      break;
    }
    case View::Actions: {
      const auto& p = state.box.members[box];
      profile(p);
      recordStats(p);
      for (int i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
        const auto* m = moveData(p.moves[i].moveId);
        if (!m) continue;
        upper(line, sizeof(line), m->name);
        const int x = (i & 1) ? ui.w / 2 + 12 : 24;
        ui.text(x, 412 + (i >> 1) * 34, line, 2, Align::Left, ui.w / 2 - 36);
      }
      const int y = ui.dialogue(160, nullptr, false) + 44;
      row(72, y, room() ? tr(STR_POKEMON_WITHDRAW) : tr(STR_POKEMON_SWAP), !selected);
      row(72, y + 54, tr(STR_POKEMON_RELEASE), selected);
      break;
    }
    case View::Release: {
      profile(state.box.members[box]);
      const int y = ui.dialogue(208, nullptr, false);
      snprintf(line, sizeof(line), tr(STR_POKEMON_RELEASE_FORMAT), name);
      ui.text(ui.w / 2, y + 40, line, 2, Align::Center, ui.w - 80);
      row(72, y + 94, tr(STR_POKEMON_NO), !selected);
      row(72, y + 144, tr(STR_POKEMON_YES), selected);
      break;
    }
    case View::Swap:
      partyList(selected);
      snprintf(line, sizeof(line), tr(STR_POKEMON_SWAP_FORMAT), name);
      ui.text(ui.w / 2, ui.dialogue(96, nullptr, false) + 40, line, 2, Align::Center, ui.w - 80);
      break;
  }
  ui.footer(tr(STR_SELECT), true);
}
}  // namespace pokemon
#endif
