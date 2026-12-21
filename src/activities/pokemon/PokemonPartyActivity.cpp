#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonPartyActivity.h"

#include <I18n.h>
#include <Memory.h>

#include <algorithm>

#include "activities/util/KeyboardEntryActivity.h"

namespace pokemon {
int PokemonPartyActivity::count() const {
  switch (view) {
    case View::List:
      return state.party.count;
    case View::Actions:
      return options;
    case View::Learn:
      return BATTLE_MOVE_SLOTS + 1;
    case View::RelearnReplace:
    case View::TmReplace:
    case View::Summary:
      return BATTLE_MOVE_SLOTS;
    case View::PickStone:
      return evoItemCount;
    case View::RelearnList:
      return relearnCount;
    case View::TmList:
      return tmCountCompat;
    case View::Evolved:
      return 0;
  }
  return 0;
}

int PokemonPartyActivity::pageStep() const { return (view == View::RelearnList || view == View::TmList) ? 9 : 1; }

const char* PokemonPartyActivity::label(Action action) {
  switch (action) {
    case Action::Lead:
      return tr(STR_POKEMON_LEAD);
    case Action::Learn:
      return tr(STR_POKEMON_LEARN);
    case Action::Evolve:
      return tr(STR_POKEMON_EVOLVE);
    case Action::TeachTm:
      return tr(STR_POKEMON_TEACH_TM);
    case Action::Relearn:
      return tr(STR_POKEMON_RELEARN);
    case Action::Rename:
      return tr(STR_POKEMON_RENAME);
    case Action::Deposit:
      return tr(STR_POKEMON_DEPOSIT);
    default:
      return tr(STR_POKEMON_SUMMARY);
  }
}

void PokemonPartyActivity::openActions() {
  const auto& p = state.party.members[slot];
  options = 0;
  actions[options++] = Action::Summary;
  if (!paused()) {
    if (slot && p.hp) actions[options++] = Action::Lead;
    if (p.pendingMoves)
      actions[options++] = Action::Learn;
    else if (readyAny(state, slot))
      actions[options++] = Action::Evolve;
    if (unlockedTmCount(state.battleProgress) > 0) actions[options++] = Action::TeachTm;
    actions[options++] = Action::Relearn;
    actions[options++] = Action::Rename;
    if (state.party.count > 1 && state.box.count < BOX_SIZE) actions[options++] = Action::Deposit;
  }
  view = View::Actions;
  selected = 0;
}

void PokemonPartyActivity::back() {
  if (view == View::List) return finish();
  if (view == View::Evolved) {
    openActions();
    return;
  }
  if (view == View::RelearnReplace) {
    view = View::RelearnList;
    selected = 0;
    return;
  }
  if (view == View::TmReplace) {
    view = View::TmList;
    selected = 0;
    return;
  }
  if (view == View::Actions) {
    view = View::List;
    selected = std::min(slot, int(state.party.count) - 1);
  } else {
    openActions();
  }
}

void PokemonPartyActivity::triggerEvolve(EvolutionItem item) {
  const auto& p = state.party.members[slot];
  displayName(evolvedOldName, sizeof(evolvedOldName), p);
  if (!service.evolvePokemon(slot, item)) {
    notice = tr(STR_POKEMON_UNAVAILABLE);
    openActions();
    return;
  }
  service.flush();
  view = View::Evolved;
  selected = 0;
}

void PokemonPartyActivity::choose() {
  if (view == View::List) {
    slot = selected;
    openActions();
    return;
  }
  if (view == View::Evolved) {
    openActions();
    return;
  }
  if (view == View::Summary) return back();

  const auto& p = state.party.members[slot];

  if (view == View::PickStone) {
    triggerEvolve(evoItems[selected]);
    return;
  }
  if (view == View::RelearnList) {
    chosenMoveId = relearnIds[selected];
    if (hasEmptyMoveSlot(p)) {
      if (service.relearnMove(slot, chosenMoveId, 0)) {
        service.flush();
        char upperMove[24];
        upper(upperMove, sizeof(upperMove), moveData(chosenMoveId)->name);
        snprintf(learnedNotice, sizeof(learnedNotice), tr(STR_POKEMON_LEARNED_FORMAT), upperMove);
        notice = learnedNotice;
        openActions();
      } else {
        notice = tr(STR_POKEMON_UNAVAILABLE);
      }
    } else {
      view = View::RelearnReplace;
      selected = 0;
    }
    return;
  }
  if (view == View::RelearnReplace) {
    if (service.relearnMove(slot, chosenMoveId, selected)) {
      service.flush();
      char upperMove[24];
      upper(upperMove, sizeof(upperMove), moveData(chosenMoveId)->name);
      snprintf(learnedNotice, sizeof(learnedNotice), tr(STR_POKEMON_LEARNED_FORMAT), upperMove);
      notice = learnedNotice;
      openActions();
    } else {
      notice = tr(STR_POKEMON_UNAVAILABLE);
    }
    return;
  }
  if (view == View::TmList) {
    chosenTmIdx = tmIds[selected];
    if (hasEmptyMoveSlot(p)) {
      if (service.teachTm(slot, chosenTmIdx, 0)) {
        service.flush();
        char upperMove[24];
        upper(upperMove, sizeof(upperMove), moveData(tmData(chosenTmIdx)->moveId)->name);
        snprintf(learnedNotice, sizeof(learnedNotice), tr(STR_POKEMON_LEARNED_FORMAT), upperMove);
        notice = learnedNotice;
        openActions();
      } else {
        notice = tr(STR_POKEMON_UNAVAILABLE);
      }
    } else {
      view = View::TmReplace;
      selected = 0;
    }
    return;
  }
  if (view == View::TmReplace) {
    if (service.teachTm(slot, chosenTmIdx, selected)) {
      service.flush();
      char upperMove[24];
      upper(upperMove, sizeof(upperMove), moveData(tmData(chosenTmIdx)->moveId)->name);
      snprintf(learnedNotice, sizeof(learnedNotice), tr(STR_POKEMON_LEARNED_FORMAT), upperMove);
      notice = learnedNotice;
      openActions();
    } else {
      notice = tr(STR_POKEMON_UNAVAILABLE);
    }
    return;
  }

  bool ok = false;
  if (view == View::Learn) {
    ok = service.resolveMove(slot, selected);
    if (ok) service.flush();
  } else {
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
        if (ok) {
          slot = 0;
          service.flush();
        }
        break;
      case Action::Deposit:
        ok = service.deposit(slot);
        if (ok) service.flush();
        break;
      case Action::Evolve:
        if (ready(p)) {
          triggerEvolve(EvolutionItem::None);
          return;
        }
        evoItemCount = availableEvolutionItems(state, slot, evoItems, 6);
        if (evoItemCount == 1) {
          triggerEvolve(evoItems[0]);
          return;
        }
        if (evoItemCount > 1) {
          view = View::PickStone;
          selected = 0;
          return;
        }
        break;
      case Action::Relearn:
        relearnCount = relearnableMoves(p, relearnIds, 16);
        if (!relearnCount) {
          notice = tr(STR_POKEMON_NO_RELEARN);
          return;
        }
        view = View::RelearnList;
        selected = 0;
        return;
      case Action::TeachTm: {
        tmCountCompat = 0;
        for (uint8_t i = 0; i < tmCount(); ++i) {
          if (!isTmUnlocked(i, state.battleProgress) || !canSpeciesLearnTm(p.speciesId, i)) continue;
          if (!knowsMove(p, tmData(i)->moveId) && tmCountCompat < sizeof(tmIds)) tmIds[tmCountCompat++] = i;
        }
        if (!tmCountCompat) {
          notice = tr(STR_POKEMON_NO_TM_COMPAT);
          return;
        }
        view = View::TmList;
        selected = 0;
        return;
      }
      case Action::Rename: {
        auto keyboard =
            makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_POKEMON_NICKNAME), p.nickname, 10);
        if (!keyboard) {
          notice = tr(STR_POKEMON_MEMORY);
          return;
        }
        startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
          if (result.isCancelled) return;
          const auto* entry = std::get_if<KeyboardResult>(&result.data);
          if (!entry) return;
          RenderLock lock(*this);
          if (service.renamePokemon(slot, entry->text.c_str())) service.flush();
          requestUpdate();
        });
        return;
      }
    }
  }
  if (!ok) notice = tr(STR_POKEMON_UNAVAILABLE);
  view = View::Actions;
  back();
}

void PokemonPartyActivity::details() {
  const auto& p = state.party.members[slot];
  char line[48];
  profile(p);
  if (view == View::Actions) {
    recordStats(p);
    const int step = options >= 7 ? 36 : (options >= 6 ? 40 : 46);
    const int pad = options >= 7 ? 22 : (options >= 6 ? 26 : 34);
    const int boxH = std::max(240, pad * 2 + std::max(0, options - 1) * step + 16);
    const int y = ui.dialogue(boxH, nullptr, false) + pad;
    for (int i = 0; i < options; ++i) row(72, y + i * step, label(actions[i]), selected == i);
    return;
  }
  if (view == View::PickStone) {
    const int top = ui.dialogue(256, nullptr, false);
    ui.center(top + 24, tr(STR_POKEMON_CHOOSE_STONE));
    for (int i = 0; i < evoItemCount; ++i) {
      const uint8_t id = static_cast<uint8_t>(evoItems[i]);
      upper(line, sizeof(line), itemData(id)->name);
      row(72, top + 64 + i * 46, line, selected == i, ui.w - 220);
      snprintf(line, sizeof(line), tr(STR_POKEMON_COUNT_FORMAT), state.bag.counts[id]);
      ui.text(ui.w - 52, top + 64 + i * 46, line, 2, Align::Right, 88);
    }
    return;
  }
  if (view == View::Learn) {
    drawMoveReplace(p, moveData(waitingMove(p)), true);
    return;
  }
  if (view == View::RelearnReplace) {
    drawMoveReplace(p, moveData(chosenMoveId), false);
    return;
  }
  if (view == View::TmReplace) {
    drawMoveReplace(p, moveData(tmData(chosenTmIdx)->moveId), false);
    return;
  }
  recordStats(p);
  const int top = ui.dialogue(320, nullptr, false);
  for (int i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    const auto* m = moveData(p.moves[i].moveId);
    if (m) upper(line, sizeof(line), m->name);
    row(68, top + 36 + i * 50, m ? line : tr(STR_POKEMON_DASH), selected == i, ui.w - 268);
    if (m) {
      snprintf(line, sizeof(line), tr(STR_POKEMON_PP_FORMAT), p.moves[i].currentPp, m->pp);
      ui.text(ui.w - 44, top + 36 + i * 50, line, 2, Align::Right, 144);
    }
  }
  const auto* m = selected < 4 ? moveData(p.moves[selected].moveId) : nullptr;
  if (m) drawMoveInfo(ui, top + 278, *m);
}

void PokemonPartyActivity::paint() {
  if (view == View::Evolved) {
    const auto& p = state.party.members[slot];
    drawEvolvedScreen(renderer, ui, evolvedOldName, p.speciesId, p.level);
    ui.footer(tr(STR_SELECT), false);
    return;
  }
  if (view == View::RelearnList || view == View::TmList) {
    const bool isTm = view == View::TmList;
    ui.header(isTm ? tr(STR_POKEMON_TEACH_TM) : tr(STR_POKEMON_RELEARN));
    const int total = isTm ? tmCountCompat : relearnCount;
    const int start = selected / 9 * 9;
    char line[48], moveName[32];
    for (int i = start; i < std::min(total, start + 9); ++i) {
      const int y = 88 + (i - start) * 54;
      if (isTm) {
        const auto* tm = tmData(tmIds[i]);
        upper(moveName, sizeof(moveName), moveData(tm->moveId)->name);
        snprintf(line, sizeof(line), "%s %s", tm->code, moveName);
      } else {
        upper(line, sizeof(line), moveData(relearnIds[i])->name);
      }
      row(68, y, line, i == selected, ui.w - 116);
    }
    const int top = ui.dialogue(128, nullptr, false);
    const uint8_t selMoveId = isTm ? tmData(tmIds[selected])->moveId : relearnIds[selected];
    if (const auto* m = moveData(selMoveId)) {
      drawMoveInfo(ui, top + 32, *m);
      snprintf(line, sizeof(line), tr(STR_POKEMON_PP_FORMAT), m->pp, m->pp);
      ui.center(top + 72, line);
    }
    ui.footer(tr(STR_SELECT), total > 1);
    return;
  }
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
