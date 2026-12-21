#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonHubActivity.h"

#include <I18n.h>
#include <Memory.h>
#include <PokemonGame.h>
#include <PokemonTrainers.h>

#include <algorithm>
#include <cstring>

#include "PokemonBagActivity.h"
#include "PokemonBattleActivity.h"
#include "PokemonBoxActivity.h"
#include "PokemonMapActivity.h"
#include "PokemonOptionsActivity.h"
#include "PokemonPartyActivity.h"
#include "PokemonPokedexActivity.h"
#include "PokemonTrainerCardActivity.h"

using namespace pokemon;

namespace {
bool isInsideArea(const char* name) {
  return strstr(name, "Forest") || strstr(name, "Moon") || strstr(name, "Tunnel") || strstr(name, "Tower") ||
         strstr(name, "Zone") || strstr(name, "Islands") || strstr(name, "Cave");
}
}  // namespace

int PokemonHubActivity::availableGymIndex() const {
  if (!state || state->savedBattle.kind != BattleKind::None) return 0;
  const auto* area = kantoArea(state->map.area);
  if (!area || !area->isTown || !area->gymIndex) return 0;
  const bool champion = state->battleProgress >= CHAMPION_GYM_INDEX;
  if (area->gymIndex <= GYM_TOWN_COUNT) {
    if (state->gauntletRound) return 0;
    // In Saffron City, Silph Co. Giovanni blocks Sabrina until defeated (exact Gen 1 progression).
    if (area->gymIndex == 6 && state->battleProgress < 6 && silphCoAvailable(*state)) return 0;
    if (champion || area->gymIndex == state->battleProgress + 1) return area->gymIndex;
    return 0;
  }
  // Indigo Plateau (League)
  if (state->battleProgress >= GYM_TOWN_COUNT) {
    return MAP_LEAGUE_GYM_INDEX + state->gauntletRound;
  }
  return 0;
}

int PokemonHubActivity::buildRows(RowKind (&out)[13]) const {
  int n = 0;
  const bool isPaused = state->savedBattle.kind != BattleKind::None;
  const auto* area = kantoArea(state->map.area);
  const bool isTown = area && area->isTown;
  const bool visiting = state->map.area != state->map.highestUnlockedArea;

  if (isPaused) {
    out[n++] = RowKind::Resume;
  } else if (isTown) {
    if (silphCoAvailable(*state)) out[n++] = RowKind::SilphCo;
    if (availableGymIndex() > 0) out[n++] = RowKind::Gym;
    if (availableTownGift(*state).speciesId != 0) out[n++] = RowKind::Gift;
    if (partyNeedsRest(state->party) && !state->gauntletRound) out[n++] = RowKind::Center;
    out[n++] = RowKind::PcBox;
    if (state->wildCount > 0) out[n++] = RowKind::Wild;
    if (visiting) out[n++] = RowKind::ReturnFrontier;
  } else {
    if (state->wildCount > 0) out[n++] = RowKind::Wild;
    if (state->trainerCount > 0) out[n++] = RowKind::Trainer;
    out[n++] = visiting ? RowKind::ReturnFrontier : RowKind::ToggleWalk;
  }

  out[n++] = RowKind::Divider;
  out[n++] = RowKind::Map;
  out[n++] = RowKind::Party;
  out[n++] = RowKind::Pokedex;
  out[n++] = RowKind::Bag;
  out[n++] = RowKind::TrainerCard;
  out[n++] = RowKind::Options;
  return n;
}

void PokemonHubActivity::launchOpening() {
  auto child = openingActivity(renderer, mappedInput, ui);
  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate opening activity");
    message = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this](const ActivityResult&) {
    RenderLock lock(*this);
    state = pokemonService().state();
    selection = 0;
    if (!pokemonService().hasActiveSave())
      finish();
    else if (pokemonService().dirty())
      saveError();
  });
}

void PokemonHubActivity::startGymBattle(int gymIndex) {
  auto child =
      makeUniqueNoThrow<PokemonBattleActivity>(renderer, mappedInput, ui, *state, BattleKind::League, gymIndex);
  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate %zu battle bytes", sizeof(PokemonBattleActivity));
    message = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this](const ActivityResult&) {
    RenderLock lock(*this);
    state = pokemonService().state();
    selection = 0;
    if (!pokemonService().flush()) saveError();
  });
}

void PokemonHubActivity::startSilphCoBattle() {
  auto child = makeUniqueNoThrow<PokemonBattleActivity>(renderer, mappedInput, ui, *state, BattleKind::Road,
                                                        SILPH_CO_TRAINER_ID);
  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate %zu battle bytes", sizeof(PokemonBattleActivity));
    message = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this](const ActivityResult&) {
    RenderLock lock(*this);
    state = pokemonService().state();
    selection = 0;
    if (!pokemonService().flush()) saveError();
  });
}

void PokemonHubActivity::openSelection() {
  RowKind rows[13];
  const int total = buildRows(rows);
  int selectable = 0;
  RowKind chosen = RowKind::Options;
  for (int i = 0; i < total; ++i) {
    if (rows[i] == RowKind::Divider) continue;
    if (selectable++ == selection) {
      chosen = rows[i];
      break;
    }
  }

  std::unique_ptr<Activity> child;
  switch (chosen) {
    case RowKind::SilphCo:
      if (silphCoAvailable(*state)) {
        confirmSilph = true;
        confirmGym = true;
        gymChoice = 0;
      }
      return;
    case RowKind::Gym:
      confirmGymIndex = availableGymIndex();
      if (confirmGymIndex > 0) {
        confirmSilph = false;
        confirmGym = true;
        gymChoice = 0;
      }
      return;
    case RowKind::Gift: {
      const auto res = pokemonService().claimTownGift();
      if (res.speciesId) {
        claimedGift = res;
        state = pokemonService().state();
        selection = 0;
        if (!pokemonService().flush()) saveError();
      } else if (res.storageFull) {
        message = tr(STR_POKEMON_BOX_FULL);
      } else {
        message = tr(STR_POKEMON_UNAVAILABLE);
      }
      return;
    }
    case RowKind::Center:
      if (pokemonService().restInTown()) {
        message = tr(STR_POKEMON_PARTY_HEALED);
        if (!pokemonService().flush()) saveError();
      } else {
        message = tr(STR_POKEMON_UNAVAILABLE);
      }
      return;
    case RowKind::ReturnFrontier:
      if (!pokemonService().flyToArea(state->map.highestUnlockedArea))
        message = tr(STR_POKEMON_UNAVAILABLE);
      else
        selection = 0;
      if (!pokemonService().flush()) saveError();
      return;
    case RowKind::ToggleWalk:
      if (!pokemonService().toggleCamp()) message = tr(STR_POKEMON_UNAVAILABLE);
      if (!pokemonService().flush()) saveError();
      return;
    case RowKind::Map:
      child = makeUniqueNoThrow<PokemonMapActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::Party:
      child = makeUniqueNoThrow<PokemonPartyActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::Pokedex:
      child = makeUniqueNoThrow<PokemonPokedexActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::Bag:
      child = makeUniqueNoThrow<PokemonBagActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::TrainerCard:
      child = makeUniqueNoThrow<PokemonTrainerCardActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::Options:
      child = makeUniqueNoThrow<PokemonOptionsActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::PcBox:
      child = makeUniqueNoThrow<PokemonBoxActivity>(renderer, mappedInput, ui, *state);
      break;
    case RowKind::Resume:
    case RowKind::Wild:
    case RowKind::Trainer: {
      BattleKind kind = chosen == RowKind::Resume ? BattleKind::None
                        : chosen == RowKind::Wild ? BattleKind::Wild
                                                  : BattleKind::Road;
      if (kind != BattleKind::None && state->gauntletRound) {
        message = tr(STR_POKEMON_LEAGUE_FIRST);
        return;
      }
      child = makeUniqueNoThrow<PokemonBattleActivity>(renderer, mappedInput, ui, *state, kind);
      break;
    }
    case RowKind::Divider:
      return;
  }

  if (!child) {
    LOG_ERR("PKMN", "Cannot allocate activity for hub entry");
    message = tr(STR_POKEMON_MEMORY);
    return;
  }
  startActivityForResult(std::move(child), [this, chosen](const ActivityResult&) {
    RenderLock lock(*this);
    state = pokemonService().state();
    if (chosen == RowKind::Options && !pokemonService().hasActiveSave()) {
      selection = 0;
      launchOpening();
      return;
    }
    if (!pokemonService().flush()) saveError();
    RowKind after[13];
    const int n = buildRows(after);
    int idx = 0;
    selection = 0;
    for (int i = 0; i < n; ++i) {
      if (after[i] == RowKind::Divider) continue;
      if (after[i] == chosen) {
        selection = idx;
        break;
      }
      ++idx;
    }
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
  auto& service = pokemonService();
  if (!Storage.exists("/pokemon/heroes/004.bmp"))
    message = tr(STR_POKEMON_ART_MISSING);
  else if (!(state = service.state()))
    message = tr(STR_POKEMON_READ_ERROR);
  else if (service.hasActiveSave() && service.dirty() && !service.flush())
    saveError();
  else if (!service.hasActiveSave()) {
    launchOpening();
    return;
  }
  requestUpdate();
}

void PokemonHubActivity::onExit() {
  pokemonService().clearReadingRecap();
  renderer.setOrientation(previous);
  if (state && !pokemonService().flush()) LOG_ERR("PKMN", "Save still pending on exit");
  Activity::onExit();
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
  } else if (claimedGift.speciesId) {
    if (confirm || back) claimedGift = {};
  } else if (confirmGym) {
    if (back) {
      confirmGym = false;
      confirmSilph = false;
    } else if (delta) {
      gymChoice = (gymChoice + delta + 2) % 2;
    } else if (confirm) {
      const bool silph = confirmSilph;
      const int idx = confirmGymIndex;
      confirmGym = false;
      confirmSilph = false;
      if (gymChoice == 0) {
        if (silph)
          startSilphCoBattle();
        else if (idx > 0)
          startGymBattle(idx);
      }
    }
  } else if (back) {
    finish();
    return;
  } else if (confirm) {
    openSelection();
  } else {
    RowKind rows[13];
    const int total = buildRows(rows);
    int n = 0;
    for (int i = 0; i < total; ++i)
      if (rows[i] != RowKind::Divider) ++n;
    selection = (selection + delta + n) % n;
  }
  requestUpdate();
}

void PokemonHubActivity::journey() {
  const auto& map = state->map;
  const auto* area = kantoArea(map.area);
  char line[80];
  char place[40];
  upper(line, sizeof(line), area->name);
  ui.text(24, 50, line, 4, Align::Left, ui.w - 48);

  const int route = map.area + area->isTown;
  const bool visiting = map.area != map.highestUnlockedArea;
  bool drewBar = false;
  if (visiting) {
    upper(place, sizeof(place), area->name);
    snprintf(line, sizeof(line), tr(STR_POKEMON_VISITING_FORMAT), place);
    ui.text(24, 90, line, 2, Align::Left, ui.w - 48);
  } else if (map.area == MAP_INDIGO_PLATEAU) {
    if (state->gauntletRound > 0) {
      snprintf(line, sizeof(line), tr(STR_POKEMON_LEAGUE_ROUND_FORMAT), state->gauntletRound + 1);
      ui.text(24, 90, line, 2, Align::Left, ui.w - 48);
    } else if (state->battleProgress >= CHAMPION_GYM_INDEX) {
      ui.text(24, 90, tr(STR_POKEMON_CHAMPION_CAVE), 2, Align::Left, ui.w - 48);
    } else {
      ui.text(24, 90, tr(STR_POKEMON_LEAGUE_READY), 2, Align::Left, ui.w - 48);
    }
  } else if (!area->isTown && map.camping) {
    upper(place, sizeof(place), area->name);
    snprintf(line, sizeof(line),
             isInsideArea(area->name) ? tr(STR_POKEMON_STAYING_IN_FORMAT) : tr(STR_POKEMON_STAYING_ON_FORMAT), place);
    ui.text(24, 90, line, 2, Align::Left, ui.w - 48);
  } else if (area->isTown && area->gymIndex > 0 && area->gymIndex <= GYM_TOWN_COUNT &&
             state->battleProgress < area->gymIndex) {
    if (area->gymIndex == 6 && silphCoAvailable(*state)) {
      ui.text(24, 90, tr(STR_POKEMON_BEAT_SILPH), 2, Align::Left, ui.w - 48);
    } else {
      shortPlaceName(place, sizeof(place), area->name);
      snprintf(line, sizeof(line), tr(STR_POKEMON_BEAT_GYM_FORMAT), place);
      ui.text(24, 90, line, 2, Align::Left, ui.w - 48);
    }
    if (route < MAP_INDIGO_PLATEAU && map.bankedSteps > 0) {
      const auto* road = kantoArea(route);
      snprintf(line, sizeof(line), tr(STR_POKEMON_TIME_FORMAT), map.bankedSteps, road->stepsToNext);
      ui.text(ui.w - 24, 112, line, 2, Align::Right, 160);
      ui.bar(24, 114, ui.w - 196, 12, map.bankedSteps, road->stepsToNext);
      drewBar = true;
    }
  } else if (route < MAP_INDIGO_PLATEAU) {
    const auto* road = kantoArea(route);
    const auto* next = kantoArea(route + 1);
    char dest[32];
    shortPlaceName(dest, sizeof(dest), next->name);
    if (area->isTown) {
      char roadName[32];
      upper(roadName, sizeof(roadName), road->name);
      if (strlen(roadName) + strlen(dest) <= 18)
        snprintf(line, sizeof(line), tr(STR_POKEMON_NEXT_ROUTE_FORMAT), roadName, dest);
      else
        snprintf(line, sizeof(line), tr(STR_POKEMON_HEADING_TO_FORMAT), dest);
      ui.text(24, 90, line, 2, Align::Left, ui.w - 48);
      if (map.bankedSteps > 0) {
        snprintf(line, sizeof(line), tr(STR_POKEMON_TIME_FORMAT), map.bankedSteps, road->stepsToNext);
        ui.text(ui.w - 24, 112, line, 2, Align::Right, 160);
        ui.bar(24, 114, ui.w - 196, 12, map.bankedSteps, road->stepsToNext);
        drewBar = true;
      }
    } else {
      snprintf(line, sizeof(line), tr(STR_POKEMON_WALKING_TO_FORMAT), dest);
      ui.text(24, 90, line, 2, Align::Left, ui.w - 212);
      snprintf(line, sizeof(line), tr(STR_POKEMON_TIME_FORMAT), map.steps, road->stepsToNext);
      ui.text(ui.w - 24, 90, line, 2, Align::Right, 160);
      ui.bar(24, 114, ui.w - 48, 12, map.steps, road->stepsToNext);
      drewBar = true;
    }
  }

  const uint32_t recapMinutes = pokemonService().recentReadingMinutes();
  const uint32_t recapXp = pokemonService().recentReadingXp();
  const bool hasRecap = recapMinutes > 0;
  if (hasRecap) {
    if (recapMinutes >= 60)
      snprintf(line, sizeof(line), tr(STR_POKEMON_RECAP_HR_FORMAT), recapMinutes / 60, recapMinutes % 60, recapXp);
    else
      snprintf(line, sizeof(line), tr(STR_POKEMON_RECAP_MIN_FORMAT), recapMinutes, recapXp);
    ui.text(ui.w / 2, drewBar ? 132 : 118, line, 2, Align::Center, ui.w - 48);
  }

  const auto& lead = state->party.members[0];
  const int x = ui.w / 2 + 10;
  const int spriteTop = hasRecap ? 156 : 144;
  const int spriteHeight = hasRecap ? 142 : 154;
  ui.art.front(renderer, lead.speciesId, Rect{x - 208, spriteTop, 192, spriteHeight}, 3);
  if (lead.nickname[0])
    snprintf(line, sizeof(line), "%s", lead.nickname);
  else
    upper(line, sizeof(line), speciesData(lead.speciesId)->name);
  const int infoTop = spriteTop + 14;
  ui.text(x, infoTop, line, 2, Align::Left, ui.w - x - 24);
  snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), lead.level);
  ui.text(x, infoTop + 30, line);
  const int maxHp = recordMaxHp(lead);
  ui.hp(x, infoTop + 60, ui.w - 32, lead.hp, maxHp);
  snprintf(line, sizeof(line), tr(STR_POKEMON_HP_FORMAT), lead.hp, maxHp);
  ui.text(ui.w - 32, infoTop + 90, line, 2, Align::Right, 180);

  const auto& bag = state->bag;
  const unsigned balls =
      bag[BagItem::PokeBall] + bag[BagItem::GreatBall] + bag[BagItem::UltraBall] + bag[BagItem::MasterBall];
  const unsigned medicine = bag[BagItem::Potion] + bag[BagItem::SuperPotion] + bag[BagItem::HyperPotion] +
                            bag[BagItem::Revive] + bag[BagItem::FullRestore] + bag[BagItem::FullHeal];
  snprintf(line, sizeof(line), tr(STR_POKEMON_BAG_FORMAT), balls, medicine);
  bool move = false, evolve = false;
  for (int i = 0; i < state->party.count; ++i) {
    const auto& p = state->party.members[i];
    move |= p.pendingMoves != 0;
    evolve |= readyAny(*state, i);
  }
  ui.center(move || evolve ? 308 : 322, line);
  if (move || evolve)
    ui.center(334, move && evolve ? tr(STR_POKEMON_CHOICES) : move ? tr(STR_POKEMON_NEW_MOVE) : tr(STR_POKEMON_EVOLVE));
}

void PokemonHubActivity::menu() {
  const int top = ui.dialogue(352, tr(STR_POKEMON_START), false);
  RowKind rows[13];
  const int total = buildRows(rows);
  int selectable = 0;
  bool hasDivider = false;
  for (int i = 0; i < total; ++i) {
    if (rows[i] == RowKind::Divider)
      hasDivider = true;
    else
      ++selectable;
  }
  const int innerH = 352 - 36 - (hasDivider ? 14 : 0);
  const int step = std::min(36, innerH / std::max(1, selectable));
  int y = top + 24;
  int idx = 0;
  char left[40], right[32];

  for (int i = 0; i < total; ++i) {
    const RowKind kind = rows[i];
    if (kind == RowKind::Divider) {
      renderer.fillRect(48, y - 3, ui.w - 96, 1);
      y += 10;
      continue;
    }
    left[0] = '\0';
    right[0] = '\0';
    const char* label = left;
    const char* badge = nullptr;
    switch (kind) {
      case RowKind::Resume:
        label = tr(STR_POKEMON_RESUME);
        break;
      case RowKind::SilphCo:
        label = tr(STR_POKEMON_SILPH_CO);
        badge = tr(STR_POKEMON_GIOVANNI);
        break;
      case RowKind::Gym: {
        const int gymIdx = availableGymIndex();
        const auto* area = kantoArea(state->map.area);
        if (gymIdx >= MAP_LEAGUE_GYM_INDEX) {
          label = tr(STR_POKEMON_POKEMON_LEAGUE);
          if (const auto* g = gymData(gymIdx)) {
            upper(right, sizeof(right), g->leaderName);
            badge = right;
          }
        } else {
          char place[24];
          shortPlaceName(place, sizeof(place), area->name);
          snprintf(left, sizeof(left), tr(STR_POKEMON_TOWN_GYM_FORMAT), place);
          if (const auto* g = gymData(gymIdx)) {
            upper(right, sizeof(right), g->leaderName);
            badge = right;
          }
        }
        break;
      }
      case RowKind::Gift:
        label = tr(STR_POKEMON_GIFT_ROW);
        badge = tr(STR_POKEMON_CLAIM);
        break;
      case RowKind::Center:
        label = tr(STR_POKEMON_CENTER);
        badge = tr(STR_POKEMON_HEAL);
        break;
      case RowKind::PcBox:
        label = tr(STR_POKEMON_PC);
        break;
      case RowKind::Wild:
        label = tr(STR_POKEMON_WILD);
        snprintf(right, sizeof(right), "%d", state->wildCount);
        badge = right;
        break;
      case RowKind::Trainer:
        label = tr(STR_POKEMON_TRAINER);
        snprintf(right, sizeof(right), "%d", state->trainerCount);
        badge = right;
        break;
      case RowKind::ReturnFrontier: {
        char dest[24];
        shortPlaceName(dest, sizeof(dest), kantoArea(state->map.highestUnlockedArea)->name);
        snprintf(left, sizeof(left), tr(STR_POKEMON_RETURN_TO_FORMAT), dest);
        break;
      }
      case RowKind::ToggleWalk:
        if (state->map.camping && state->map.area + 1 <= MAP_INDIGO_PLATEAU) {
          char dest[24];
          shortPlaceName(dest, sizeof(dest), kantoArea(state->map.area + 1)->name);
          snprintf(left, sizeof(left), tr(STR_POKEMON_WALK_TO_FORMAT), dest);
        } else {
          label = tr(STR_POKEMON_STAY_ON_ROUTE);
        }
        break;
      case RowKind::Map:
        label = tr(STR_POKEMON_MAP);
        break;
      case RowKind::Party:
        label = tr(STR_POKEMON_TITLE);
        break;
      case RowKind::Pokedex:
        label = tr(STR_POKEMON_POKEDEX);
        snprintf(right, sizeof(right), tr(STR_POKEMON_RATIO_FORMAT), markedCount(state->caught), KANTO_SPECIES_COUNT);
        badge = right;
        break;
      case RowKind::Bag:
        label = tr(STR_POKEMON_ITEM);
        break;
      case RowKind::TrainerCard:
        label = tr(STR_POKEMON_TRAINER_CARD);
        break;
      case RowKind::Options:
        label = tr(STR_POKEMON_OPTIONS);
        break;
      case RowKind::Divider:
        break;
    }
    if (idx++ == selection) ui.cursor(48, y);
    const int labelW = badge ? ui.w - 230 : ui.w - 124;
    ui.text(80, y, label, 2, Align::Left, labelW);
    if (badge) ui.text(ui.w - 54, y, badge, 2, Align::Right, 136);
    y += step;
  }
}

void PokemonHubActivity::renderGymConfirm() {
  const bool league = !confirmSilph && confirmGymIndex >= MAP_LEAGUE_GYM_INDEX;
  const bool firstLeague = league && state->gauntletRound == 0;
  char line[64], artPath[48];
  const uint8_t portraitId = confirmSilph ? 8 : static_cast<uint8_t>(confirmGymIndex);
  const bool hasArt = ui.art.drawScaled(renderer, pokemonGymArtPath(portraitId, artPath, sizeof(artPath)),
                                        Rect{ui.w / 2 - 120, 96, 240, 236});
  const int titleY = hasArt ? 356 : 200;
  const int subY = hasArt ? 406 : 264;
  if (confirmSilph) {
    ui.header(tr(STR_POKEMON_SILPH_CO));
    ui.center(titleY, tr(STR_POKEMON_GIOVANNI), 3);
    ui.center(subY, tr(STR_POKEMON_SILPH_CO));
  } else if (league) {
    ui.header(tr(STR_POKEMON_POKEMON_LEAGUE));
    if (const auto* g = gymData(confirmGymIndex)) {
      upper(line, sizeof(line), g->leaderName);
      ui.center(titleY, line, 3);
    } else {
      ui.center(titleY, tr(STR_POKEMON_POKEMON_LEAGUE), 3);
    }
    if (firstLeague) ui.center(subY, tr(STR_POKEMON_LEAGUE_INTRO));
  } else {
    char place[24];
    shortPlaceName(place, sizeof(place), kantoArea(state->map.area)->name);
    snprintf(line, sizeof(line), tr(STR_POKEMON_TOWN_GYM_FORMAT), place);
    ui.header(line);
    const auto* g = gymData(confirmGymIndex);
    char leader[24];
    upper(leader, sizeof(leader), g ? g->leaderName : "");
    ui.center(titleY, leader, 3);
    ui.center(subY, line);
  }
  const int top = ui.dialogue(192, nullptr, false);
  ui.center(top + 28, firstLeague ? tr(STR_POKEMON_READY_Q) : tr(STR_POKEMON_CHALLENGE_Q));
  if (gymChoice == 0) ui.cursor(68, top + 82);
  ui.text(100, top + 82, tr(STR_POKEMON_FIGHT));
  if (gymChoice == 1) ui.cursor(68, top + 128);
  ui.text(100, top + 128, tr(STR_POKEMON_NOT_YET));
  ui.footer(tr(STR_SELECT), true);
}

void PokemonHubActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (message) {
    ui.header(tr(STR_POKEMON_TITLE));
    ui.box(Rect{16, ui.h / 2 - 56, ui.w - 32, 112});
    ui.center(ui.h / 2 - 8, message);
    ui.footer(retrySave ? tr(STR_POKEMON_RETRY) : nullptr);
  } else if (claimedGift.speciesId) {
    drawGiftScreen(renderer, ui, claimedGift.speciesId, claimedGift.level, claimedGift.joinedParty);
    ui.footer(tr(STR_SELECT), false);
  } else if (confirmGym) {
    renderGymConfirm();
  } else if (state && state->starterSpeciesId) {
    ui.header(tr(STR_POKEMON_HUB));
    journey();
    menu();
    ui.footer(tr(STR_SELECT), true);
  }
  renderer.displayBuffer();
}
#endif
