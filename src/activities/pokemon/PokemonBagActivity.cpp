#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonBagActivity.h"

#include <I18n.h>

#include <algorithm>

namespace pokemon {
void PokemonBagActivity::reloadBag() {
  items.load(state.bag, true, false);
  unlockedTmTotal = 0;
  for (uint8_t i = 0; i < tmCount(); ++i) {
    if (isTmUnlocked(i, state.battleProgress) && unlockedTmTotal < sizeof(unlockedTms)) {
      unlockedTms[unlockedTmTotal++] = i;
    }
  }
}

int PokemonBagActivity::count() const {
  switch (view) {
    case View::Bag:
      return items.size + (hasTmCase() ? 1 : 0);
    case View::UseTarget:
    case View::TmParty:
      return state.party.count;
    case View::TmList:
      return unlockedTmTotal;
    case View::TmReplace:
      return BATTLE_MOVE_SLOTS;
    case View::Evolved:
      return 0;
  }
  return 0;
}

int PokemonBagActivity::pageStep() const { return (view == View::Bag || view == View::TmList) ? 9 : 1; }

void PokemonBagActivity::back() {
  switch (view) {
    case View::Bag:
      return finish();
    case View::UseTarget:
      view = View::Bag;
      selected = std::max(0, std::min(item + (hasTmCase() ? 1 : 0), count() - 1));
      item = -1;
      return;
    case View::Evolved:
      reloadBag();
      view = View::Bag;
      selected = std::max(0, std::min(item + (hasTmCase() ? 1 : 0), std::max(0, count() - 1)));
      item = -1;
      return;
    case View::TmList:
      view = View::Bag;
      selected = 0;
      return;
    case View::TmParty:
      view = View::TmList;
      selected = 0;
      for (int i = 0; i < unlockedTmTotal; ++i) {
        if (unlockedTms[i] == selectedTmIdx) {
          selected = i;
          break;
        }
      }
      return;
    case View::TmReplace:
      view = View::TmParty;
      selected = targetPartySlot;
      return;
  }
}

void PokemonBagActivity::choose() {
  if (view == View::Evolved) return back();
  if (view == View::Bag) {
    if (!count()) return;
    if (paused()) {
      notice = tr(STR_POKEMON_PAUSED);
      return;
    }
    if (hasTmCase() && selected == 0) {
      view = View::TmList;
      selected = 0;
      return;
    }
    const int bagIdx = selected - (hasTmCase() ? 1 : 0);
    if (itemData(items.ids[bagIdx])->category == ItemCategory::Ball) {
      notice = tr(STR_POKEMON_IN_WILD);
      return;
    }
    item = bagIdx;
    view = View::UseTarget;
    selected = 0;
    return;
  }
  if (view == View::UseTarget) {
    const auto id = items.ids[item];
    const bool stone = itemData(id)->category == ItemCategory::Stone;
    if (stone) {
      displayName(evolvedOldName, sizeof(evolvedOldName), state.party.members[selected]);
      targetPartySlot = selected;
      if (!service.evolvePokemon(selected, static_cast<EvolutionItem>(id))) {
        notice = tr(STR_POKEMON_NO_EFFECT);
        return;
      }
      service.flush();
      view = View::Evolved;
      selected = 0;
      return;
    }
    if (!service.heal(static_cast<BagItem>(id), selected)) {
      notice = tr(STR_POKEMON_NO_EFFECT);
      return;
    }
    service.flush();
    reloadBag();
    back();
    return;
  }
  if (view == View::TmList) {
    if (!unlockedTmTotal) return;
    selectedTmIdx = unlockedTms[selected];
    view = View::TmParty;
    selected = 0;
    return;
  }
  if (view == View::TmParty) {
    targetPartySlot = selected;
    const auto& p = state.party.members[targetPartySlot];
    const auto* tm = tmData(selectedTmIdx);
    if (!canSpeciesLearnTm(p.speciesId, selectedTmIdx) || knowsMove(p, tm->moveId)) {
      notice = tr(STR_POKEMON_NO_EFFECT);
      return;
    }
    if (hasEmptyMoveSlot(p)) {
      if (service.teachTm(targetPartySlot, selectedTmIdx, 0)) {
        service.flush();
        char moveName[24];
        upper(moveName, sizeof(moveName), moveData(tm->moveId)->name);
        snprintf(learnedNotice, sizeof(learnedNotice), tr(STR_POKEMON_LEARNED_FORMAT), moveName);
        notice = learnedNotice;
        back();
      } else {
        notice = tr(STR_POKEMON_NO_EFFECT);
      }
      return;
    }
    view = View::TmReplace;
    selected = 0;
    return;
  }
  if (view == View::TmReplace) {
    const auto* tm = tmData(selectedTmIdx);
    if (service.teachTm(targetPartySlot, selectedTmIdx, selected)) {
      service.flush();
      char moveName[24];
      upper(moveName, sizeof(moveName), moveData(tm->moveId)->name);
      snprintf(learnedNotice, sizeof(learnedNotice), tr(STR_POKEMON_LEARNED_FORMAT), moveName);
      notice = learnedNotice;
      view = View::TmParty;
      selected = targetPartySlot;
    } else {
      notice = tr(STR_POKEMON_NO_EFFECT);
    }
  }
}

void PokemonBagActivity::paint() {
  if (view == View::Evolved) {
    const auto& p = state.party.members[targetPartySlot];
    drawEvolvedScreen(renderer, ui, evolvedOldName, p.speciesId, p.level);
    ui.footer(tr(STR_SELECT), false);
    return;
  }
  if (view == View::UseTarget) {
    ui.header(tr(STR_POKEMON_ITEM));
    partyList(selected);
    char line[48];
    snprintf(line, sizeof(line), tr(STR_POKEMON_USE_FORMAT), itemData(items.ids[item])->name);
    ui.center(ui.dialogue(96, nullptr, false) + 40, line);
    ui.footer(tr(STR_SELECT), state.party.count > 1);
    return;
  }
  if (view == View::TmList) {
    ui.header(tr(STR_POKEMON_TM_CASE));
    const int start = selected / 9 * 9;
    char line[48], moveName[32];
    for (int i = start; i < std::min<int>(unlockedTmTotal, start + 9); ++i) {
      const int y = 88 + (i - start) * 54;
      const auto* tm = tmData(unlockedTms[i]);
      upper(moveName, sizeof(moveName), moveData(tm->moveId)->name);
      snprintf(line, sizeof(line), "%s %s", tm->code, moveName);
      row(68, y, line, i == selected, ui.w - 116);
    }
    const int top = ui.dialogue(128, nullptr, false);
    const auto* tm = tmData(unlockedTms[selected]);
    if (const auto* m = moveData(tm->moveId)) {
      drawMoveInfo(ui, top + 32, *m);
      snprintf(line, sizeof(line), tr(STR_POKEMON_PP_FORMAT), m->pp, m->pp);
      ui.center(top + 72, line);
    }
    ui.footer(tr(STR_SELECT), unlockedTmTotal > 1);
    return;
  }
  if (view == View::TmParty) {
    const auto* tm = tmData(selectedTmIdx);
    char line[48], moveName[24];
    upper(moveName, sizeof(moveName), moveData(tm->moveId)->name);
    snprintf(line, sizeof(line), "%s %s", tm->code, moveName);
    ui.header(line);
    for (int i = 0; i < state.party.count; ++i) {
      const auto& p = state.party.members[i];
      const int y = 78 + i * 90;
      if (i == selected) ui.cursor(22, y + 16);
      ui.art.drawScaled(renderer, pokemonSpeciesArtPath(p.speciesId, false, line, sizeof(line)),
                        Rect{44, y - 7, 80, 60}, 2);
      displayName(line, sizeof(line), p);
      ui.text(136, y, line, 2, Align::Left, ui.w - 280);
      const char* tag = knowsMove(p, tm->moveId)                        ? tr(STR_POKEMON_KNOWN)
                        : canSpeciesLearnTm(p.speciesId, selectedTmIdx) ? tr(STR_POKEMON_ABLE)
                                                                        : tr(STR_POKEMON_NOT_ABLE);
      ui.text(ui.w - 24, y, tag, 2, Align::Right, 112);
      level(ui.w - 24, y + 30, p.level);
    }
    ui.center(ui.dialogue(96, nullptr, false) + 40, tr(STR_POKEMON_CHOOSE_PARTY));
    ui.footer(tr(STR_SELECT), state.party.count > 1);
    return;
  }
  if (view == View::TmReplace) {
    ui.header(tr(STR_POKEMON_TM_CASE));
    const auto& p = state.party.members[targetPartySlot];
    profile(p);
    drawMoveReplace(p, moveData(tmData(selectedTmIdx)->moveId), false);
    ui.footer(tr(STR_SELECT), true);
    return;
  }

  ui.header(tr(STR_POKEMON_ITEM));
  const int total = count();
  if (!total) {
    ui.center(ui.h / 2, tr(STR_POKEMON_EMPTY));
  } else {
    const int start = selected / 9 * 9;
    const bool tmOffset = hasTmCase();
    for (int i = start; i < std::min(total, start + 9); ++i) {
      const int y = 88 + (i - start) * 54;
      if (tmOffset && i == 0) {
        row(72, y, tr(STR_POKEMON_TM_CASE), i == selected, ui.w - 220);
        char cnt[16];
        snprintf(cnt, sizeof(cnt), tr(STR_POKEMON_RATIO_FORMAT), unlockedTmTotal, tmCount());
        ui.text(ui.w - 52, y, cnt, 2, Align::Right, 88);
      } else {
        itemRow(y, items.ids[i - (tmOffset ? 1 : 0)], i == selected);
      }
    }
    const int top = ui.dialogue(128, nullptr, false);
    if (tmOffset && selected == 0) {
      // Crisp Game Boy disc emblem for TM Case.
      renderer.fillRoundedRect(54, top + 40, 48, 48, 24, Color::Black);
      renderer.fillRoundedRect(60, top + 46, 36, 36, 18, Color::White);
      renderer.fillRoundedRect(70, top + 56, 16, 16, 8, Color::Black);
      renderer.fillRoundedRect(74, top + 60, 8, 8, 4, Color::White);
      ui.text(126, top + 36, tr(STR_POKEMON_TM_DESC_1), 2, Align::Left, ui.w - 166);
      ui.text(126, top + 68, tr(STR_POKEMON_TM_DESC_2), 2, Align::Left, ui.w - 166);
    } else {
      drawBagItemDescription(renderer, ui, top, items.ids[selected - (tmOffset ? 1 : 0)]);
    }
  }
  ui.footer(total ? tr(STR_SELECT) : nullptr, total > 1);
}
}  // namespace pokemon
#endif
