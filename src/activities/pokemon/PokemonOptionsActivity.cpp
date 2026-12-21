#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonOptionsActivity.h"

#include <I18n.h>
#include <Memory.h>

#include "PokemonBoxActivity.h"

namespace pokemon {
void PokemonOptionsActivity::refreshSlots() {
  currentSlot = PokemonStore::activeSlot();
  for (uint8_t i = 0; i < SAVE_SLOT_COUNT; ++i) {
    if (i == currentSlot) {
      SaveSlotSummary s{};
      if (state.starterSpeciesId && state.party.count) {
        s.occupied = true;
        s.leadSpeciesId = state.party.members[0].speciesId;
        s.leadLevel = state.party.members[0].level;
        s.badges = state.battleProgress > GYM_TOWN_COUNT ? GYM_TOWN_COUNT : state.battleProgress;
        s.caught = static_cast<uint16_t>(markedCount(state.caught));
        s.readingMinutes = state.readingMinutes;
      }
      summaries[i] = s;
    } else if (!PokemonStore::peekSlot(i, summaries[i])) {
      summaries[i] = {};
    }
  }
}

int PokemonOptionsActivity::count() const {
  if (pickingSlot) return SAVE_SLOT_COUNT;
  return onRoute ? 3 : 2;
}

void PokemonOptionsActivity::back() {
  if (pickingSlot) {
    pickingSlot = false;
    selected = 1;
    return;
  }
  finish();
}

void PokemonOptionsActivity::choose() {
  if (pickingSlot) {
    const uint8_t target = static_cast<uint8_t>(selected);
    if (target == currentSlot) {
      pickingSlot = false;
      selected = 1;
      return;
    }
    if (paused()) {
      notice = tr(STR_POKEMON_SLOT_BUSY);
      return;
    }
    if (!service.switchSlot(target)) {
      notice = tr(STR_POKEMON_SLOT_ERROR);
      return;
    }
    finish();
    return;
  }
  if (selected == 0) {
    if (!PokemonStore::setSleepCardEnabled(!sleepCard)) notice = tr(STR_POKEMON_SAVE_ERROR);
    sleepCard = PokemonStore::sleepCardEnabled();
    return;
  }
  if (selected == 1) {
    refreshSlots();
    pickingSlot = true;
    selected = currentSlot;
    return;
  }
  // PC Box shortcut when on a route.
  auto child = makeUniqueNoThrow<PokemonBoxActivity>(renderer, mappedInput, ui, state);
  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate %zu box bytes", sizeof(PokemonBoxActivity));
    notice = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this](const ActivityResult&) {
    RenderLock lock(*this);
    if (!service.flush()) notice = tr(STR_POKEMON_SAVE_ERROR);
  });
}

void PokemonOptionsActivity::paint() {
  ui.header(pickingSlot ? tr(STR_POKEMON_SAVE_SLOTS) : tr(STR_POKEMON_OPTIONS));
  char line[64];
  if (pickingSlot) {
    const int top = 112;
    for (int i = 0; i < SAVE_SLOT_COUNT; ++i) {
      const int y = top + i * 116;
      const auto& s = summaries[i];
      if (selected == i) ui.cursor(22, y + 20);
      if (s.occupied) {
        ui.art.drawScaled(renderer, pokemonSpeciesArtPath(s.leadSpeciesId, false, line, sizeof(line)),
                          Rect{44, y + 4, 80, 60}, 2);
      }
      snprintf(line, sizeof(line), tr(STR_POKEMON_SLOT_LABEL_FORMAT), i + 1);
      ui.text(136, y + 4, line, 2, Align::Left, 128);
      if (i == currentSlot) renderer.fillRect(136, y + 26, 96, 3);
      if (s.occupied) {
        char species[24];
        upper(species, sizeof(species), speciesData(s.leadSpeciesId)->name);
        ui.text(136, y + 40, species, 2, Align::Left, ui.w - 310);
        snprintf(line, sizeof(line), tr(STR_POKEMON_SLOT_META_FORMAT), s.leadLevel, s.badges);
        ui.text(ui.w - 28, y + 40, line, 2, Align::Right, 168);
      } else {
        ui.text(136, y + 40, tr(STR_POKEMON_SLOT_EMPTY_LABEL), 2, Align::Left, 160);
      }
    }
    const int dlg = ui.dialogue(112, nullptr, false);
    const auto& sel = summaries[selected];
    if (sel.occupied) {
      snprintf(line, sizeof(line), tr(STR_POKEMON_DEX_SIMPLE_FORMAT), sel.caught);
      ui.center(dlg + 28, line);
      snprintf(line, sizeof(line), tr(STR_POKEMON_TIME_SIMPLE_FORMAT),
               static_cast<unsigned long>(sel.readingMinutes / 60),
               static_cast<unsigned long>(sel.readingMinutes % 60));
      ui.center(dlg + 60, line);
    } else {
      ui.center(dlg + 44, tr(STR_POKEMON_NEW));
    }
  } else {
    row(68, 128, sleepCard ? tr(STR_POKEMON_SLEEP_ON) : tr(STR_POKEMON_SLEEP_OFF), selected == 0, ui.w - 104);
    snprintf(line, sizeof(line), tr(STR_POKEMON_SAVE_SLOT_FORMAT), currentSlot + 1);
    row(68, 200, line, selected == 1, ui.w - 104);
    if (onRoute) row(68, 272, tr(STR_POKEMON_PC), selected == 2, ui.w - 104);
  }
  ui.footer(tr(STR_SELECT), true);
}
}  // namespace pokemon
#endif
