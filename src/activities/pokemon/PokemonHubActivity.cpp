#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonHubActivity.h"

#include <I18n.h>
#include <Memory.h>
#include <PokemonGame.h>

#include <cstring>

#include "PokemonBagActivity.h"
#include "PokemonBattleActivity.h"
#include "PokemonBoxActivity.h"
#include "PokemonGymsActivity.h"
#include "PokemonMapActivity.h"
#include "PokemonPartyActivity.h"

using namespace pokemon;

void PokemonHubActivity::openSelection() {
  const int index = selection - specials();
  if (index == menuRows - 1) {
    if (!PokemonStore::setSleepCardEnabled(!sleepCard)) message = tr(STR_POKEMON_SAVE_ERROR);
    sleepCard = PokemonStore::sleepCardEnabled();
    return;
  }
  if (index == 2) {
    nextCard(1);
    return;
  }
  // Only the visible child needs storage. It must survive render callbacks.
  std::unique_ptr<Activity> child;
  switch (index) {
    case 0:
      child = makeUniqueNoThrow<PokemonMapActivity>(renderer, mappedInput, ui, *state);
      break;
    case 1:
      child = makeUniqueNoThrow<PokemonPartyActivity>(renderer, mappedInput, ui, *state);
      break;
    case 3:
      child = makeUniqueNoThrow<PokemonBagActivity>(renderer, mappedInput, ui, *state);
      break;
    case 4:
      child = makeUniqueNoThrow<PokemonGymsActivity>(renderer, mappedInput, ui, *state);
      break;
    case 5:
      child = makeUniqueNoThrow<PokemonBoxActivity>(renderer, mappedInput, ui, *state);
      break;
    default: {
      BattleKind kind = state->savedBattle.kind != BattleKind::None ? BattleKind::None
                        : !selection && state->wildCount            ? BattleKind::Wild
                                                                    : BattleKind::Road;
      if (kind != BattleKind::None && state->gauntletRound) {
        message = tr(STR_POKEMON_LEAGUE_FIRST);
        return;
      }
      child = makeUniqueNoThrow<PokemonBattleActivity>(renderer, mappedInput, ui, *state, kind);
    }
  }
  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate activity for entry %d", index);
    message = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this, index](const ActivityResult&) {
    RenderLock lock(*this);
    selection = index < 0 ? 0 : specials() + index;
    if (!pokemonService().flush()) saveError();
  });
}

void PokemonHubActivity::saveError() {
  retrySave = true;
  message = tr(STR_POKEMON_SAVE_ERROR);
}

void PokemonHubActivity::onEnter() {
  Activity::onEnter();
  previous = renderer.getOrientation();
  if (renderer.getScreenWidth() > renderer.getScreenHeight()) renderer.setOrientation(GfxRenderer::Portrait);
  ui.load();
  sleepCard = PokemonStore::sleepCardEnabled();
  auto& service = pokemonService();
  if (!Storage.exists("/pokemon/heroes/004.bmp"))
    message = tr(STR_POKEMON_ART_MISSING);
  else if (!(state = service.state()))
    message = tr(STR_POKEMON_READ_ERROR);
  else if (service.hasActiveSave() && service.dirty() && !service.flush())
    saveError();
  else if (!service.hasActiveSave()) {
    auto child = openingActivity(renderer, mappedInput, ui);
    if (child) {
      startActivityForResult(std::move(child), [this](const ActivityResult&) {
        if (!pokemonService().hasActiveSave())
          finish();
        else if (pokemonService().dirty())
          saveError();
      });
      return;
    }
    LOG_ERR("PKMN", "Cannot allocate opening activity");
    message = tr(STR_POKEMON_MEMORY);
  }
  requestUpdate();
}
void PokemonHubActivity::onExit() {
  renderer.setOrientation(previous);
  if (state && !pokemonService().flush()) LOG_ERR("PKMN", "Save still pending on exit");
  Activity::onExit();
}
int PokemonHubActivity::specials() const {
  return state->savedBattle.kind != BattleKind::None ? 1 : (state->wildCount > 0) + (state->trainerCount > 0);
}
void PokemonHubActivity::nextCard(int step) {
  for (int i = 0; i < KANTO_SPECIES_COUNT; ++i) {
    card = (card + KANTO_SPECIES_COUNT - 1 + step) % KANTO_SPECIES_COUNT + 1;
    if (isSpeciesMarked(state->caught, card)) return;
  }
  card = 0;
}
void PokemonHubActivity::loop() {
  using Button = MappedInputManager::Button;
  const bool back = mappedInput.wasReleased(Button::Back), confirm = mappedInput.wasReleased(Button::Confirm);
  const int delta = direction(mappedInput);
  if (!back && !confirm && !delta) return;
  RenderLock lock(*this);
  if (message) {
    if (!confirm && !back) return;
    if (!state || !state->starterSpeciesId) {
      finish();
      return;
    }
    if (retrySave && !pokemonService().flush()) {
      if (back) finish();
      return;
    }
    retrySave = false;
    message = nullptr;
  } else if (card) {
    if (back || confirm)
      card = 0;
    else
      nextCard(delta);
  } else if (back) {
    finish();
    return;
  } else if (confirm) {
    openSelection();
  } else {
    const int n = menuRows + specials();
    selection = (selection + delta + n) % n;
  }
  requestUpdate();
}

void PokemonHubActivity::journey() {
  const auto& map = state->map;
  const auto* area = kantoArea(map.area);
  // Names come from the existing species and map data. Only UI prose uses translation keys.
  char line[80];
  upper(line, sizeof(line), area->name);
  ui.text(24, 62, line, 4, Align::Left, ui.w - 48);
  const int route = map.area + area->isTown;
  if (map.camping)
    ui.text(24, 116, tr(STR_POKEMON_CAMP));
  else if (route < MAP_INDIGO_PLATEAU) {
    const auto* road = kantoArea(route);
    const auto* next = kantoArea(route + 1);
    char dest[32];
    snprintf(dest, sizeof(dest), "%s", next->name);
    if (auto* suffix = strstr(dest, " City")) *suffix = 0;
    if (area->isTown && strlen(road->name) + strlen(dest) <= 15)
      snprintf(line, sizeof(line), tr(STR_POKEMON_ROUTE_FORMAT), road->name, dest);
    else
      snprintf(line, sizeof(line), tr(STR_POKEMON_DEST_FORMAT), dest);
    ui.text(24, 116, line, 2, Align::Left, ui.w - 212);
    const int steps = area->isTown ? map.bankedSteps : map.steps;
    snprintf(line, sizeof(line), tr(STR_POKEMON_TIME_FORMAT), steps, road->stepsToNext);
    ui.text(ui.w - 24, 116, line, 2, Align::Right, 156);
    ui.bar(24, 146, ui.w - 48, 12, steps, road->stepsToNext);
  }
  const auto& lead = state->party.members[0];
  const int x = ui.w / 2 + 10;
  ui.art.front(renderer, lead.speciesId, Rect{x - 208, 170, 192, 180}, 3);
  if (lead.nickname[0])
    snprintf(line, sizeof(line), "%s", lead.nickname);
  else
    upper(line, sizeof(line), speciesData(lead.speciesId)->name);
  ui.text(x, 200, line, 2, Align::Left, ui.w - x - 24);
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), lead.level);
  ui.text(x, 232, line);
  const int maxHp = recordMaxHp(lead);
  ui.hp(x, 264, ui.w - 32, lead.hp, maxHp);
  snprintf(line, sizeof(line), tr(STR_POKEMON_HP_FORMAT), lead.hp, maxHp);
  ui.text(ui.w - 32, 295, line, 2, Align::Right, 180);
  snprintf(line, sizeof(line), tr(STR_POKEMON_BAG_FORMAT), state->bag[BagItem::PokeBall], state->bag[BagItem::Potion]);
  bool move = false, evolve = false;
  for (int i = 0; i < state->party.count; ++i) {
    const auto& p = state->party.members[i];
    move |= p.pendingMoves != 0;
    evolve |= ready(p);
  }
  ui.center(move || evolve ? 344 : 360, line);
  if (move || evolve)
    ui.center(374, move && evolve ? tr(STR_POKEMON_CHOICES) : move ? tr(STR_POKEMON_NEW_MOVE) : tr(STR_POKEMON_EVOLVE));
}
void PokemonHubActivity::menu() {
  const int top = ui.dialogue(320, tr(STR_POKEMON_START), false);
  const int extra = specials();
  const int step = (extra ? 280 : 288) / (menuRows + extra);
  const char* rows[] = {tr(STR_POKEMON_MAP),  tr(STR_POKEMON_TITLE), tr(STR_POKEMON_POKEDEX),
                        tr(STR_POKEMON_ITEM), tr(STR_POKEMON_GYMS),  tr(STR_POKEMON_PC)};
  int y = top + (extra ? 26 : 37), index = 0;
  auto row = [&](const char* label, int count = 0) {
    if (index++ == selection) ui.cursor(48, y);
    ui.text(80, y, label);
    if (count) {
      char value[8];
      snprintf(value, sizeof(value), "%d", count);
      ui.text(ui.w - 56, y, value, 2, Align::Right, 32);
    }
    y += step;
  };
  if (state->savedBattle.kind != BattleKind::None)
    row(tr(STR_POKEMON_RESUME));
  else {
    if (state->wildCount) row(tr(STR_POKEMON_WILD), state->wildCount);
    if (state->trainerCount) row(tr(STR_POKEMON_TRAINER), state->trainerCount);
  }
  if (extra) {
    renderer.fillRect(48, y - 5, ui.w - 96, 1);
    y += 10;
  }
  for (const auto* label : rows) row(label);
  row(sleepCard ? tr(STR_POKEMON_SLEEP_ON) : tr(STR_POKEMON_SLEEP_OFF));
}
void PokemonHubActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (card && ui.art.card(renderer, card, Rect{0, 0, ui.w, ui.h})) {
    renderer.displayBuffer();
    return;
  }
  if (message || card) {
    renderer.clearScreen();
    ui.header(tr(STR_POKEMON_TITLE));
    ui.box(Rect{16, ui.h / 2 - 56, ui.w - 32, 112});
    ui.center(ui.h / 2 - 8, card ? tr(STR_POKEMON_ART_MISSING) : message);
    ui.footer(retrySave ? tr(STR_POKEMON_RETRY) : nullptr);
  } else if (state && state->starterSpeciesId) {
    ui.header(tr(STR_POKEMON_HUB));
    journey();
    menu();
    ui.footer(tr(STR_SELECT), true);
  }
  renderer.displayBuffer();
}
#endif
