#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonOptionsActivity.h"

#include <I18n.h>
#include <Memory.h>

#include "PokemonBoxActivity.h"

namespace pokemon {
void PokemonOptionsActivity::refreshSlots() {
  currentSlot = PokemonStore::activeSlot();
  for (uint8_t i = 0; i < SAVE_SLOT_COUNT; ++i) {
    if (!PokemonStore::peekSlot(i, summaries[i])) summaries[i] = {};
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
      snprintf(line, sizeof(line), tr(STR_POKEMON_SLOT_LABEL_FORMAT), i + 1);
      row(68, y, line, selected == i, 128);
      if (i == currentSlot) renderer.fillRect(68, y + 22, 96, 3);
      if (s.occupied) {
        char species[24];
        upper(species, sizeof(species), speciesData(s.leadSpeciesId)->name);
        ui.text(68, y + 36, species, 2, Align::Left, ui.w - 248);
        snprintf(line, sizeof(line), tr(STR_POKEMON_SLOT_META_FORMAT), s.leadLevel, s.badges);
        ui.text(ui.w - 36, y + 36, line, 2, Align::Right, 176);
      } else {
        ui.text(68, y + 36, tr(STR_POKEMON_SLOT_EMPTY_LABEL), 2, Align::Left, 160);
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
