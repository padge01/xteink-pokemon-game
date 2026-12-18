#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonPartyActivity.h"

#include <I18n.h>

#include <algorithm>
namespace pokemon {
int PokemonPartyActivity::count() const {
  switch (view) {
    case View::List:
      return state.party.count;
    case View::Actions:
      return options;
    case View::Learn:
      return BATTLE_MOVE_SLOTS + 1;
    default:
      return BATTLE_MOVE_SLOTS;
  }
}
const char* PokemonPartyActivity::label(Action action) const {
  switch (action) {
    case Action::Lead:
      return tr(STR_POKEMON_LEAD);
    case Action::Learn:
      return tr(STR_POKEMON_LEARN);
    case Action::Evolve:
      return tr(STR_POKEMON_EVOLVE);
    case Action::Deposit:
      return tr(STR_POKEMON_DEPOSIT);
    default:
      return tr(STR_POKEMON_SUMMARY);
  }
}
void PokemonPartyActivity::back() {
  if (view == View::List) return finish();
  if (view == View::Actions) {
    view = View::List;
    selected = std::min(slot, int(state.party.count) - 1);
  } else {
    view = View::Actions;
    selected = 0;
  }
}
void PokemonPartyActivity::choose() {
  if (view == View::List) {
    slot = selected;
    const auto& p = state.party.members[slot];
    options = 0;
    actions[options++] = Action::Summary;
    if (!paused()) {
      if (slot && p.hp) actions[options++] = Action::Lead;
      if (p.pendingMoves)
        actions[options++] = Action::Learn;
      else if (ready(p))
        actions[options++] = Action::Evolve;
      if (state.party.count > 1 && state.box.count < BOX_SIZE) actions[options++] = Action::Deposit;
    }
    view = View::Actions;
    selected = 0;
    return;
  }
  if (view == View::Summary) return back();
  bool ok = false;
  if (view == View::Learn) {
    ok = service.resolveMove(slot, selected);
  } else
    switch (actions[selected]) {
      case Action::Summary:
        view = View::Summary;
        selected = 0;
        return;
      case Action::Learn:
        view = View::Learn;
        selected = 0;
        return;
      case Action::Lead:
        ok = service.setLead(slot);
        if (ok) slot = 0;
        break;
      case Action::Deposit:
        ok = service.deposit(slot);
        break;
      case Action::Evolve:
        ok = service.evolvePokemon(slot);
        break;
    }
  if (!ok) notice = tr(STR_POKEMON_UNAVAILABLE);
  view = View::Actions;
  back();
}
void PokemonPartyActivity::details() {
  const auto& p = state.party.members[slot];
  const auto& species = *speciesData(p.speciesId);
  char line[48];
  ui.art.front(renderer, p.speciesId, Rect{20, 66, 180, 180}, 3);
  upper(line, sizeof(line), species.name);
  ui.text(208, 92, line, 2, Align::Left, ui.w - 232);
  snprintf(line, sizeof(line), tr(STR_POKEMON_NUMBER_LEVEL_FORMAT), p.speciesId, p.level);
  ui.text(208, 136, line);
  ui.text(208, 180, typeName(species.primaryType));
  ui.text(208, 210, species.secondaryType == PokemonType::None ? nullptr : typeName(species.secondaryType));
  if (view == View::Actions) {
    int y = ui.dialogue(256, nullptr, false) + 44;
    for (int i = 0; i < options; ++i) row(72, y + i * 50, label(actions[i]), selected == i);
    return;
  }
  const bool learning = view == View::Learn;
  if (learning) {
    ui.center(284, tr(STR_POKEMON_REPLACE));
    upper(line, sizeof(line), moveData(waitingMove(p))->name);
    ui.center(322, line, 3);
  } else {
    snprintf(line, sizeof(line), tr(STR_POKEMON_TOTAL_XP_FORMAT), p.totalXp);
    ui.center(300, line);
  }
  int top = ui.dialogue(320, nullptr, false);
  for (int i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    const auto* m = moveData(p.moves[i].moveId);
    if (m) upper(line, sizeof(line), m->name);
    row(68, top + 36 + i * 50, m ? line : tr(STR_POKEMON_DASH), selected == i, ui.w - 268);
    if (m) {
      snprintf(line, sizeof(line), tr(STR_POKEMON_PP_FORMAT), p.moves[i].currentPp, m->pp);
      ui.text(ui.w - 44, top + 36 + i * 50, line, 2, Align::Right, 144);
    }
  }
  if (learning) row(68, top + 236, tr(STR_POKEMON_SKIP), selected == 4);
  const auto* m = selected < 4 ? moveData(p.moves[selected].moveId) : nullptr;
  if (m) ui.center(top + 278, typeName(m->type));
}
void PokemonPartyActivity::paint() {
  ui.header(tr(STR_POKEMON_TITLE));
  if (view == View::List) {
    partyList(selected, true);
    ui.center(ui.dialogue(96, nullptr, false) + 41, tr(STR_POKEMON_CHOOSE_PARTY));
  } else
    details();
  ui.footer(tr(STR_SELECT), true);
}
}  // namespace pokemon
#endif
