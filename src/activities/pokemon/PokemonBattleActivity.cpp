#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonBattleActivity.h"

#include <I18n.h>
#include <Memory.h>
#include <PokemonTms.h>
#include <PokemonTrainers.h>

#include <algorithm>
#include <cstring>

#include "activities/util/KeyboardEntryActivity.h"

namespace pokemon {
namespace {
const char* trainerName(TrainerClass trainer) {
  switch (trainer) {
    case TrainerClass::Youngster:
      return tr(STR_POKEMON_YOUNGSTER);
    case TrainerClass::BugCatcher:
      return tr(STR_POKEMON_BUG_CATCHER);
    case TrainerClass::Hiker:
      return tr(STR_POKEMON_HIKER);
    case TrainerClass::Swimmer:
      return tr(STR_POKEMON_SWIMMER);
    case TrainerClass::Ace:
      return tr(STR_POKEMON_ACE);
    case TrainerClass::Lass:
      return tr(STR_POKEMON_LASS);
    case TrainerClass::RocketGrunt:
      return tr(STR_POKEMON_ROCKET_GRUNT);
    case TrainerClass::SuperNerd:
      return tr(STR_POKEMON_SUPER_NERD);
    case TrainerClass::Pokemaniac:
      return tr(STR_POKEMON_POKEMANIAC);
    case TrainerClass::Channeler:
      return tr(STR_POKEMON_CHANNELER);
    case TrainerClass::Gambler:
      return tr(STR_POKEMON_GAMBLER);
    case TrainerClass::Beauty:
      return tr(STR_POKEMON_BEAUTY);
    case TrainerClass::Biker:
      return tr(STR_POKEMON_BIKER);
    case TrainerClass::Fisher:
      return tr(STR_POKEMON_FISHER);
    case TrainerClass::BirdKeeper:
      return tr(STR_POKEMON_BIRD_KEEPER);
    case TrainerClass::BlackBelt:
      return tr(STR_POKEMON_BLACK_BELT);
    case TrainerClass::Juggler:
      return tr(STR_POKEMON_JUGGLER);
    default:
      return tr(STR_POKEMON_COOLTRAINER);
  }
}
const char* effect(BattleLogEvent e) {
  using E = BattleLogEvent;
  switch (e) {
    case E::MoveMissed:
      return tr(STR_POKEMON_MISS);
    case E::MoveNoEffect:
      return tr(STR_POKEMON_IMMUNE);
    case E::MoveSuperEffective:
      return tr(STR_POKEMON_SUPER);
    case E::MoveNotVeryEffective:
      return tr(STR_POKEMON_WEAK);
    case E::StatusPreventedMove:
      return tr(STR_POKEMON_STOPPED);
    case E::ConfusionSelfHit:
      return tr(STR_POKEMON_SELF_HIT);
    case E::StatRaised:
      return tr(STR_POKEMON_RAISED);
    case E::StatLowered:
      return tr(STR_POKEMON_LOWERED);
    case E::StatusCured:
      return tr(STR_POKEMON_CURED);
    case E::InflictedStatus:
      return tr(STR_POKEMON_INFLICTED);
    case E::OneHitKo:
      return tr(STR_POKEMON_KO);
    case E::MoveFailed:
    case E::StatChangeFailed:
    case E::NothingHappened:
      return tr(STR_POKEMON_FAILED);
    case E::Flinched:
      return tr(STR_POKEMON_FLINCH);
    case E::ChargingMove:
      return tr(STR_POKEMON_CHARGE);
    case E::Trapped:
      return tr(STR_POKEMON_TRAPPED);
    case E::MustRecharge:
      return tr(STR_POKEMON_RECHARGE);
    case E::MoveDisabled:
      return tr(STR_POKEMON_DISABLED);
    default:
      return nullptr;
  }
}
}  // namespace
int PokemonBattleActivity::count() const {
  switch (view) {
    case View::Queue:
      return kind == BattleKind::Wild ? state.wildCount : state.trainerCount;
    case View::Encounter:
    case View::BoxFull:
    case View::Resume:
    case View::ConfirmForfeit:
    case View::Nickname:
      return 2;
    case View::Menu:
      return 4;
    case View::Moves:
      return moveCount;
    case View::Items:
      return items.size;
    case View::Target:
    case View::Switch:
      return state.party.count;
    default:
      return 0;
  }
}
int PokemonBattleActivity::pageStep() const { return view == View::Items ? 9 : 1; }

const char* PokemonBattleActivity::opponentTitle() const {
  if (kind == BattleKind::League) {
    if (const auto* g = gymData(gym)) return g->leaderName;
    return tr(STR_POKEMON_POKEMON_LEAGUE);
  }
  if (kind == BattleKind::Road) {
    if (battle.trainerId == SILPH_CO_TRAINER_ID) return tr(STR_POKEMON_GIOVANNI);
    if (const auto* fixed = kantoTrainer(battle.trainerId)) return trainerName(fixed->trainerClass);
    if (hasRoadClass) return trainerName(roadClass);
    return tr(STR_POKEMON_TRAINER);
  }
  return state.map.area == MAP_CERULEAN_CAVE ? tr(STR_POKEMON_POST_GAME) : tr(STR_POKEMON_WILD);
}

void PokemonBattleActivity::drawFoeBalls(int x, int y) {
  for (int i = 0; i < battle.foeCount; ++i) {
    const int bx = x + i * 20;
    const bool alive = i >= battle.foeSlot;
    renderer.fillRoundedRect(bx, y, 14, 14, 7, Color::Black);
    if (alive) {
      // Filled Pokeball pip: dark top dome, white lower half + center button.
      renderer.fillRect(bx + 2, y + 7, 10, 5, false);
      renderer.fillRect(bx + 1, y + 6, 12, 2);
      renderer.fillRect(bx + 5, y + 5, 4, 4);
      renderer.fillRect(bx + 6, y + 6, 2, 2, false);
    } else {
      // Fainted Pokeball pip: hollow outline ring.
      renderer.fillRoundedRect(bx + 2, y + 2, 10, 10, 5, Color::White);
      renderer.fillRect(bx + 5, y + 6, 4, 2);
    }
  }
}

void PokemonBattleActivity::drawHallOfFame() {
  ui.header(tr(STR_POKEMON_HALL));
  const int n = std::min<int>(state.party.count, PARTY_SIZE);
  const int cols = n == 1 ? 1 : 2;
  const int rows = (n + cols - 1) / cols;
  const int topBox = ui.dialogue(84, nullptr, true);
  const int gridTop = 52;
  const int availH = topBox - 4 - gridTop;
  const int cellH = availH / rows;
  const int cellW = (ui.w - 24) / cols;
  char name[32], line[48];
  for (int i = 0; i < n; ++i) {
    const auto& p = state.party.members[i];
    const int c = i % cols;
    const int r = i / cols;
    const int cx = 12 + c * cellW + cellW / 2;
    const int cy = gridTop + r * cellH + std::max(0, (cellH - 188) / 2);
    ui.art.front(renderer, p.speciesId, Rect{cx - 84, cy, 168, 168}, 3);
    displayName(name, sizeof(name), p);
    snprintf(line, sizeof(line), "%s Lv%u", name, p.level);
    ui.textTight(cx, cy + 170, line, 2, Align::Center, cellW - 8);
  }
  ui.center(topBox + 18, tr(STR_POKEMON_KANTO_CHAMPION), 2);
  ui.center(topBox + 48, tr(STR_POKEMON_CAVE_UNLOCKED), 2);
}

void PokemonBattleActivity::onEnter() {
  Activity::onEnter();
  if (kind == BattleKind::None)
    show(View::Resume);
  else if (kind == BattleKind::League || (kind == BattleKind::Road && gym == SILPH_CO_TRAINER_ID))
    begin();
  else if (count() == 0) {
    finish();
    return;
  } else if (count() == 1) {
    wildSlot = 0;
    show(View::Encounter);
  }
  requestUpdate();
}
void PokemonBattleActivity::onExit() {
  if (active && !service.pauseBattle()) LOG_ERR("PKMN", "Battle pause write pending");
  PokemonScreen::onExit();
}
void PokemonBattleActivity::begin() {
  switch (kind) {
    case BattleKind::None:
      active = service.resumeBattle();
      break;
    case BattleKind::Wild:
      active = service.startWild(wildSlot);
      break;
    case BattleKind::Road:
      if (gym != SILPH_CO_TRAINER_ID && wildSlot < state.trainerCount) {
        roadClass = state.trainers[wildSlot].trainerClass;
        hasRoadClass = true;
      }
      active = gym == SILPH_CO_TRAINER_ID ? service.startSilphCo() : service.startRoadTrainer(wildSlot);
      break;
    case BattleKind::League:
      active = service.startLeague(gym);
      break;
  }
  if (!active) {
    show(View::Result);
    return;
  }
  kind = battle.kind;
  gym = battle.gymIndex;
  phase = service.battlePhase();
  command();
}
void PokemonBattleActivity::command() {
  if (phase == BattlePhase::MustSwitch) {
    show(View::Switch);
    while (selected < state.party.count && !state.party.members[selected].hp) ++selected;
  } else
    show(View::Menu);
}
void PokemonBattleActivity::back() {
  if (view == View::ConfirmForfeit)
    show(View::Resume);
  else if (view == View::Encounter && (kind == BattleKind::Wild ? state.wildCount : state.trainerCount) > 1)
    show(View::Queue);
  else if (view == View::Target) {
    view = View::Items;
    selected = item;
  } else if (view == View::Moves || view == View::Items || (view == View::Switch && phase != BattlePhase::MustSwitch))
    command();
  else
    finish();
}
void PokemonBattleActivity::selectMoves() {
  const auto& p = battle.player;
  moveCount = 0;
  uint8_t forced = p.bideTurnsRemaining ? BIDE_MOVE_ID : p.forcedMoveId;
  bool usable = false;
  for (uint8_t i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    const auto& m = p.moves[i];
    if (!m.moveId || (forced && m.moveId != forced)) continue;
    slots[moveCount++] = i;
    if (forced || (m.currentPp && (!p.disableTurnsRemaining || p.disabledMoveSlot != i))) usable = true;
  }
  if (!usable) {
    slots[0] = BATTLE_MOVE_SLOTS;
    moveCount = 1;
  }
  int defaultMove = 0;
  const uint8_t preferred = lastMove[battle.playerSlot];
  for (int i = 0; i < moveCount; ++i) {
    if (slots[i] == preferred && preferred < BATTLE_MOVE_SLOTS) {
      const auto& m = p.moves[preferred];
      if (forced || (m.currentPp && (!p.disableTurnsRemaining || p.disabledMoveSlot != preferred))) defaultMove = i;
      break;
    }
  }
  show(View::Moves);
  selected = defaultMove;
}
void PokemonBattleActivity::choose() {
  switch (view) {
    case View::Queue:
      wildSlot = selected;
      show(View::Encounter);
      return;
    case View::Encounter:
      if (!selected) {
        if (kind == BattleKind::Wild && boxFull()) {
          show(View::BoxFull);
          return;
        }
        begin();
        return;
      }
      if (!(kind == BattleKind::Wild ? service.dismissWildEncounter(wildSlot) : service.dismissRoadTrainer(wildSlot))) {
        notice = tr(STR_POKEMON_UNAVAILABLE);
        return;
      }
      if ((kind == BattleKind::Wild ? state.wildCount : state.trainerCount) == 0)
        finish();
      else if ((kind == BattleKind::Wild ? state.wildCount : state.trainerCount) == 1) {
        wildSlot = 0;
        show(View::Encounter);
      } else
        show(View::Queue);
      return;
    case View::BoxFull:
      if (!selected) {
        finish();
        return;
      }
      begin();
      return;
    case View::Resume:
      if (selected)
        show(View::ConfirmForfeit);
      else
        begin();
      return;
    case View::ConfirmForfeit:
      if (!selected) {
        show(View::Resume);
        return;
      }
      if (service.forfeitBattle())
        finish();
      else
        notice = tr(STR_POKEMON_UNAVAILABLE);
      return;
    case View::Result:
      if (phase == BattlePhase::Caught) {
        show(View::Nickname);
        return;
      }
      if (gift.speciesId) {
        show(View::Gift);
        return;
      }
      finish();
      return;
    case View::Nickname: {
      if (selected == 0) {
        finish();
        return;
      }
      auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_POKEMON_NICKNAME), "", 10);
      if (!keyboard) {
        finish();
        return;
      }
      startActivityForResult(std::move(keyboard), [this](const ActivityResult& res) {
        if (!res.isCancelled) {
          if (const auto* entry = std::get_if<KeyboardResult>(&res.data)) {
            RenderLock lock(*this);
            const bool ok = caughtToParty ? service.renamePokemon(caughtSlot, entry->text.c_str())
                                          : service.renameBoxPokemon(caughtSlot, entry->text.c_str());
            if (ok) service.flush();
          }
        }
        finish();
      });
      return;
    }
    case View::Gift:
      finish();
      return;
    case View::Menu:
      switch (selected) {
        case 0:
          selectMoves();
          return;
        case 1:
          show(View::Switch);
          return;
        case 2:
          items.load(state.bag, false, kind == BattleKind::Wild);
          if (items.size)
            show(View::Items);
          else
            notice = tr(STR_POKEMON_EMPTY);
          return;
        default:
          if (kind != BattleKind::Wild) {
            notice = tr(STR_POKEMON_NO_RUN);
            return;
          }
      }
      break;
    case View::Items:
      if (static_cast<BagItem>(items.ids[selected]) <= BagItem::MasterBall) break;
      item = selected;
      view = View::Target;
      selected = battle.playerSlot;
      return;
    default:
      break;
  }
  act();
}
void PokemonBattleActivity::describe(int line, const BattleActionResult& action,
                                     const std::array<BattleMoveSlot, BATTLE_MOVE_SLOTS>& moves, bool enemy) {
  if (!action.acted) return;
  const auto* m = moveData(action.redirectedMoveId               ? action.redirectedMoveId
                           : action.moveSlot < BATTLE_MOVE_SLOTS ? moves[action.moveSlot].moveId
                                                                 : STRUGGLE_MOVE_ID);
  const char* note = effect(action.event);
  using E = BattleLogEvent;
  bool skipped = action.event == E::StatusPreventedMove || action.event == E::MustRecharge ||
                 action.event == E::Trapped || action.event == E::Flinched || action.event == E::ConfusionSelfHit;
  char name[24]{};
  if (m && !skipped) upper(name, sizeof(name), m->name);
  if (enemy) {
    snprintf(lines[line], sizeof(lines[0]), tr(STR_POKEMON_FOE_FORMAT), skipped ? note : name);
  } else if (!skipped)
    snprintf(lines[line], sizeof(lines[0]), tr(STR_POKEMON_ATTACK_FORMAT), name);
  if (note && (!enemy || !skipped))
    snprintf(lines[line + 1], sizeof(lines[0]), "%s", note);
  else if (action.critical)
    snprintf(lines[line + 1], sizeof(lines[0]), "%s", tr(STR_POKEMON_CRITICAL));
}
void PokemonBattleActivity::act() {
  // The session clears its snapshot at the end of a fight. Keep only the
  // names' IDs, move slots and XP counters needed for this refresh.
  const auto own = battle.player.moves, other = battle.opponent.moves;
  const auto player = battle.playerSlot;
  const auto id = battle.player.speciesId;
  foe = battle.opponent.realSpeciesId();
  const auto& record = state.party.members[player];
  const auto xp = record.totalXp;
  const auto lv = record.level;
  const auto partySize = state.party.count;
  const auto foeSlot = battle.foeSlot;
  const auto prevProgress = state.battleProgress;
  BattleStep step;
  const char* action = nullptr;
  if (view == View::Moves) {
    step = service.useMove(slots[selected]);
    if (step.accepted && slots[selected] < BATTLE_MOVE_SLOTS) lastMove[player] = slots[selected];
  } else if (view == View::Switch) {
    step = service.switchPokemon(selected);
    action = tr(STR_POKEMON_SWITCHED);
  } else if (view == View::Items) {
    step = service.throwBall(static_cast<BagItem>(items.ids[selected]));
    action = tr(STR_POKEMON_BROKE_FREE);
  } else if (view == View::Target) {
    step = service.useItem(static_cast<BagItem>(items.ids[item]), selected);
    action = tr(STR_POKEMON_HEALED);
  } else {
    step = service.run();
    action = tr(STR_POKEMON_NO_ESCAPE);
  }
  if (!step.accepted) {
    notice = view == View::Moves    ? tr(STR_POKEMON_NO_PP)
             : view == View::Target ? tr(STR_POKEMON_NO_EFFECT)
                                    : tr(STR_POKEMON_UNAVAILABLE);
    return;
  }
  phase = step.phase;
  active = phase == BattlePhase::AwaitingAction || phase == BattlePhase::MustSwitch;
  memset(lines, 0, sizeof(lines));
  if (action && (active || phase == BattlePhase::Lost)) snprintf(lines[0], sizeof(lines[0]), "%s", action);
  if (step.turn.player.acted) {
    char name[24];
    upper(name, sizeof(name), speciesData(id)->name);
    describe(1, step.turn.player, own, false);
    if (lines[1][0])
      snprintf(lines[0], sizeof(lines[0]), tr(STR_POKEMON_USED_FORMAT), name);
    else
      snprintf(lines[0], sizeof(lines[0]), "%s", name);
  }
  describe(3, step.turn.opponent, other, true);
  const bool nextFoe = active && battle.foeSlot != foeSlot;
  if (record.totalXp > xp) {
    snprintf(lines[3], sizeof(lines[0]), tr(STR_POKEMON_GAIN_FORMAT), record.totalXp - xp);
    lines[4][0] = 0;
    if (lv < record.level)
      snprintf(lines[4], sizeof(lines[0]), tr(STR_POKEMON_LEVEL_UP_FORMAT), record.level);
    else if (!nextFoe)
      snprintf(lines[4], sizeof(lines[0]), tr(STR_POKEMON_LEVEL_FORMAT), record.level);
  }
  if (nextFoe) {
    // Keep a level-up and the hit's effect. The arena names the next foe too.
    char* free = !lines[4][0] ? lines[4] : !lines[2][0] ? lines[2] : nullptr;
    char name[24];
    upper(name, sizeof(name), speciesData(battle.opponent.speciesId)->name);
    if (free) snprintf(free, sizeof(lines[0]), tr(STR_POKEMON_NEXT_FOE_FORMAT), name);
  }
  if (phase == BattlePhase::Caught) {
    caughtToParty = state.party.count > partySize;
    caughtSlot =
        caughtToParty ? static_cast<uint8_t>(state.party.count - 1) : static_cast<uint8_t>(state.box.count - 1);
    snprintf(lines[2], sizeof(lines[0]), "%s", caughtToParty ? tr(STR_POKEMON_JOINED) : tr(STR_POKEMON_SENT_PC));
  }
  if (phase == BattlePhase::Lost) {
    memset(lines, 0, sizeof(lines));
    snprintf(lines[0], sizeof(lines[0]), "%s", tr(STR_POKEMON_BLACKOUT_1));
    char town[32];
    shortPlaceName(town, sizeof(town), kantoArea(state.map.area)->name);
    snprintf(lines[1], sizeof(lines[0]), tr(STR_POKEMON_BLACKOUT_2_FORMAT), town);
    snprintf(lines[2], sizeof(lines[0]), "%s", tr(STR_POKEMON_BLACKOUT_3));
  }
  if (phase == BattlePhase::Won) {
    gift = service.lastGift();
    const uint8_t newTms =
        state.battleProgress > prevProgress
            ? static_cast<uint8_t>(unlockedTmCount(state.battleProgress) - unlockedTmCount(prevProgress))
            : 0;
    const auto& rewards = service.lastRewards();
    int rewardCount = 0;
    for (const auto& r : rewards)
      if (r.count) ++rewardCount;
    if (rewardCount > 0 || newTms > 0) {
      lines[0][0] = lines[1][0] = lines[2][0] = 0;
      int out = 0;
      for (const auto& r : rewards) {
        if (!r.count || out >= 3) continue;
        char itemName[24];
        if (r.itemId == static_cast<uint8_t>(BagItem::PokeBall))
          snprintf(itemName, sizeof(itemName), "%s", tr(STR_POKEMON_BALL));
        else
          upper(itemName, sizeof(itemName), itemData(r.itemId)->name);
        snprintf(lines[out++], sizeof(lines[0]), tr(STR_POKEMON_REWARD_ITEM_FORMAT), r.count, itemName);
      }
      if (newTms > 0) {
        if (out < 3) {
          snprintf(lines[out], sizeof(lines[0]), tr(STR_POKEMON_NEW_TMS_FORMAT), newTms);
        } else {
          // 3 supply rewards (Gyms 7-8): keep XP or level-up on line 4 and place TM notice on line 3.
          if (lv == record.level && lines[3][0]) snprintf(lines[4], sizeof(lines[0]), "%s", lines[3]);
          snprintf(lines[3], sizeof(lines[0]), tr(STR_POKEMON_NEW_TMS_FORMAT), newTms);
        }
      }
    }
  }
  if (active)
    command();
  else
    show(View::Result);
}
void PokemonBattleActivity::arena(int top) {
  char line[72], name[32];
  const auto& enemy = battle.opponent;
  const auto& p = battle.player;
  const auto& record = state.party.members[battle.playerSlot];
  const bool legendary = speciesData(enemy.speciesId)->acquisition == Acquisition::Legendary;
  upper(name, sizeof(name), kantoArea(state.map.area)->name);
  snprintf(line, sizeof(line), tr(STR_POKEMON_BATTLE_TITLE_FORMAT), name, opponentTitle());
  ui.header(line);
  int x = legendary && ui.w < 500 ? 22 : 28;
  if (legendary) {
    snprintf(line, sizeof(line), tr(STR_POKEMON_NUMBER_FORMAT), enemy.speciesId);
    ui.text(x + 8, 64, line);
  }
  upper(name, sizeof(name), speciesData(enemy.speciesId)->name);
  ui.text(x + 8, 99, name, 3, Align::Left, 212);
  level(x + 168, 140, enemy.level);
  ui.text(x + 14, 140, status(enemy.status));
  ui.hp(x + 14, 174, x + 212, enemy.currentHp, enemy.maxHp);
  if (battle.foeCount > 1) drawFoeBalls(x + 14, 192);
  ui.bracket(x, 210, 216, false);
  const int size = legendary ? 168 : enemy.speciesId == 16 ? 132 : 192;
  ui.art.front(renderer, enemy.speciesId,
               Rect{ui.w - (legendary ? 28 : 32) - size, (legendary ? 190 : 176) - size / 2, size, size},
               legendary ? 3 : 4);
  const int left = ui.w < 500 ? 30 : 44;
  ui.art.back(renderer, p.speciesId, left, top - 10);
  x = ui.w - 224;
  upper(name, sizeof(name), speciesData(p.speciesId)->name);
  ui.text(x, top - 158, record.nickname[0] ? record.nickname : name, 2, Align::Left, 192);
  level(ui.w - 34, top - 129, p.level);
  ui.text(x, top - 129, status(p.status));
  ui.hp(x, top - 99, ui.w - 38, p.currentHp, p.maxHp);
  snprintf(line, sizeof(line), tr(STR_POKEMON_HP_FORMAT), p.currentHp, p.maxHp);
  ui.text(ui.w - 38, top - 73, line, 2, Align::Right, 176);
  ui.text(x, top - 40, tr(STR_POKEMON_EXP));
  int base = xpRequired(record.level);
  ui.bar(x + 56, top - 40, 130, 12, record.level == 100 ? 1 : record.totalXp - base,
         record.level == 100 ? 1 : xpRequired(record.level + 1) - base);
  ui.bracket(x, top - 16, 200, true);
}
void PokemonBattleActivity::summary(int x, int top, int width) {
  for (int i = 0; i < 5; ++i) ui.text(x, top + 28 + 34 * i, lines[i], 2, Align::Left, width);
}
void PokemonBattleActivity::commands(int top) {
  char name[40]{};
  if (view == View::Menu) {
    int x = ui.w - 200;
    ui.box(Rect{16, top, ui.w - 32, 208});
    renderer.fillRect(x, top + 12, 2, 184);
    if (lines[0][0] || lines[3][0])
      summary(46, top, x - 58);
    else {
      const bool wild = kind == BattleKind::Wild;
      ui.text(46, top + 48, wild ? tr(STR_POKEMON_WILD_INTRO) : opponentTitle(), 2, Align::Left, x - 58);
      upper(name, sizeof(name), speciesData(battle.opponent.speciesId)->name);
      ui.text(46, top + (wild ? 87 : 135), name, 3, Align::Left, x - 58);
      ui.text(46, top + (wild ? 135 : 87), wild ? tr(STR_POKEMON_APPEARED) : tr(STR_POKEMON_SENT_OUT));
    }
    const char* labels[] = {tr(STR_POKEMON_FIGHT), tr(STR_POKEMON_PKMN), tr(STR_POKEMON_ITEM), tr(STR_POKEMON_RUN)};
    ui.cursor(x + 24, top + 34 + selected * 42);
    for (int i = 0; i < 4; ++i) ui.text(x + 56, top + 34 + i * 42, labels[i]);
  } else {
    int x = ui.w - 272;
    ui.box(Rect{16, top, x - 32, 208});
    ui.box(Rect{x, top, 256, 208});
    for (int i = 0; i < 4; ++i) {
      const auto slot = i < moveCount ? slots[i] : BATTLE_MOVE_SLOTS;
      const auto* m = i >= moveCount
                          ? nullptr
                          : moveData(slot == BATTLE_MOVE_SLOTS ? STRUGGLE_MOVE_ID : battle.player.moves[slot].moveId);
      if (m) upper(name, sizeof(name), m->name);
      ui.text(x + 56, top + 34 + i * 42, m ? name : tr(STR_POKEMON_DASH), 2, Align::Left, 176);
      if (i == selected) ui.cursor(x + 24, top + 34 + i * 42);
      if (i != selected || !m) continue;
      ui.text(44, top + 37, tr(STR_POKEMON_TYPE));
      ui.text(60, top + 73, typeName(m->type), 2, Align::Left, x - 92);
      if (slot == BATTLE_MOVE_SLOTS)
        ui.text(44, top + 139, tr(STR_POKEMON_DASH));
      else {
        snprintf(name, sizeof(name), tr(STR_POKEMON_PP_FORMAT), battle.player.moves[slot].currentPp, m->pp);
        ui.text(44, top + 139, name, 2, Align::Left, x - 76);
      }
    }
  }
}
void PokemonBattleActivity::picker() {
  if (view == View::Switch) {
    ui.header(tr(STR_POKEMON_TITLE));
    partyList(selected);
    ui.center(ui.dialogue(96, nullptr, false) + 40,
              phase == BattlePhase::MustSwitch ? tr(STR_POKEMON_FAINTED) : tr(STR_POKEMON_CHOOSE_PARTY));
  } else if (view == View::Target) {
    ui.header(tr(STR_POKEMON_ITEM));
    partyList(selected);
    char line[48];
    snprintf(line, sizeof(line), tr(STR_POKEMON_USE_FORMAT), itemData(items.ids[item])->name);
    ui.center(ui.dialogue(96, nullptr, false) + 40, line);
  } else if (view == View::Items) {
    ui.header(tr(STR_POKEMON_ITEM));
    const int start = selected / 9 * 9;
    for (int i = start; i < std::min(items.size, start + 9); ++i)
      itemRow(88 + (i - start) * 54, items.ids[i], selected == i);
    const int top = ui.dialogue(128, nullptr, false);
    drawBagItemDescription(renderer, ui, top, items.ids[selected]);
  } else if (view == View::Nickname) {
    ui.header(tr(STR_POKEMON_CAUGHT));
    ui.art.front(renderer, foe, Rect{ui.w / 2 - 120, 128, 240, 216}, 3);
    char name[32], line[48];
    upper(name, sizeof(name), speciesData(foe)->name);
    ui.center(366, name, 3);
    const int top = ui.dialogue(176, nullptr, false);
    ui.text(48, top + 44, tr(STR_POKEMON_GIVE_NICKNAME_1));
    snprintf(line, sizeof(line), tr(STR_POKEMON_GIVE_NICKNAME_2_FORMAT), name);
    ui.text(48, top + 84, line);
    const int bx = ui.w - 144, by = top - 110;
    ui.box(Rect{bx, by, 128, 96});
    ui.cursor(bx + 20, by + 23 + 34 * selected);
    ui.text(bx + 52, by + 23, tr(STR_POKEMON_NO));
    ui.text(bx + 52, by + 57, tr(STR_POKEMON_YES));
  } else if (view == View::Queue) {
    const bool wild = kind == BattleKind::Wild;
    ui.header(wild ? tr(STR_POKEMON_WILD) : tr(STR_POKEMON_TRAINER));
    for (int i = 0; i < count(); ++i) {
      const int y = 126 + i * 98;
      char line[32];
      if (wild) upper(line, sizeof(line), speciesData(state.wild[i].speciesId)->name);
      row(64, y, wild ? line : trainerName(state.trainers[i].trainerClass), selected == i, ui.w - 220);
      if (wild && isSpeciesMarked(state.caught, state.wild[i].speciesId)) {
        caughtMark(ui.w - 140, y - 1);
        ui.text(64, y + 28, tr(STR_POKEMON_CAUGHT_TAG));
      }
      level(ui.w - 36, y, wild ? state.wild[i].level : state.trainers[i].level);
    }
  } else if (view == View::Encounter) {
    const bool wild = kind == BattleKind::Wild;
    ui.header(wild ? tr(STR_POKEMON_WILD) : tr(STR_POKEMON_TRAINER));
    char line[32];
    if (wild) {
      const auto& enc = state.wild[wildSlot];
      ui.art.front(renderer, enc.speciesId, Rect{ui.w / 2 - 120, 118, 240, 224}, 3);
      upper(line, sizeof(line), speciesData(enc.speciesId)->name);
      ui.center(362, line, 3);
      snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), enc.level);
      ui.center(404, line);
      if (isSpeciesMarked(state.caught, enc.speciesId)) {
        caughtMark(ui.w / 2 - 66, 439);
        ui.text(ui.w / 2 - 40, 440, tr(STR_POKEMON_CAUGHT_TAG));
      }
    } else {
      const auto& trn = state.trainers[wildSlot];
      char artPath[48];
      const bool hasArt = ui.art.drawScaled(
          renderer, pokemonTrainerArtPath(static_cast<uint8_t>(trn.trainerClass), artPath, sizeof(artPath)),
          Rect{ui.w / 2 - 120, 118, 240, 224});
      ui.center(hasArt ? 362 : 240, trainerName(trn.trainerClass), 3);
      snprintf(line, sizeof(line), tr(STR_POKEMON_LEVEL_FORMAT), trn.level);
      ui.center(hasArt ? 404 : 290, line);
    }
    int y = ui.dialogue(160, nullptr, false) + 44;
    row(72, y, tr(STR_POKEMON_FIGHT), selected == 0);
    row(72, y + 54, tr(STR_POKEMON_SKIP), selected == 1);
  } else if (view == View::BoxFull) {
    ui.header(tr(STR_POKEMON_WILD));
    const auto speciesId = state.wild[wildSlot].speciesId;
    ui.art.front(renderer, speciesId, Rect{ui.w / 2 - 120, 122, 240, 240}, 3);
    ui.center(388, tr(STR_POKEMON_BOX_FULL), 3);
    ui.center(434, tr(STR_POKEMON_CANNOT_CATCH));
    int y = ui.dialogue(160, nullptr, false) + 44;
    row(72, y, tr(STR_POKEMON_BACK), selected == 0);
    row(72, y + 54, tr(STR_POKEMON_FIGHT_ONLY), selected == 1);
  } else {
    ui.header(tr(STR_POKEMON_RESUME));
    const bool confirm = view == View::ConfirmForfeit;
    ui.art.front(renderer, battle.opponent.speciesId, Rect{ui.w / 2 - 120, 122, 240, 240}, 3);
    char name[32];
    upper(name, sizeof(name), speciesData(battle.opponent.speciesId)->name);
    ui.center(400, confirm ? tr(STR_POKEMON_FORFEIT_ASK) : name);
    int y = ui.dialogue(160, nullptr, false) + 44;
    row(72, y, confirm ? tr(STR_POKEMON_NO) : tr(STR_POKEMON_RESUME), selected == 0);
    row(72, y + 54, confirm ? tr(STR_POKEMON_YES) : tr(STR_POKEMON_FORFEIT), selected == 1);
  }
}
void PokemonBattleActivity::result() {
  if (view == View::Gift) {
    drawGiftScreen(renderer, ui, gift.speciesId, gift.level, gift.joinedParty);
    return;
  }
  if (phase == BattlePhase::Won && gym == CHAMPION_GYM_INDEX) {
    drawHallOfFame();
    return;
  }
  const char* title = tr(STR_POKEMON_UNAVAILABLE);
  switch (phase) {
    case BattlePhase::Won:
      title = gym == CHAMPION_GYM_INDEX ? tr(STR_POKEMON_HALL) : tr(STR_POKEMON_VICTORY);
      break;
    case BattlePhase::Lost:
      title = tr(STR_POKEMON_DEFEAT);
      break;
    case BattlePhase::Caught:
      title = tr(STR_POKEMON_CAUGHT);
      break;
    case BattlePhase::Fled:
      title = tr(STR_POKEMON_ESCAPED);
      break;
    default:
      break;
  }
  ui.header(tr(STR_POKEMON_TITLE));
  ui.center(94, title, 3);
  if (!foe) return;
  ui.art.front(renderer, foe, Rect{ui.w / 2 - 120, 170, 240, 216}, 3);
  char name[32];
  upper(name, sizeof(name), speciesData(foe)->name);
  ui.center(408, name, 3);
  if (phase == BattlePhase::Caught) {
    const int top = ui.dialogue(160, nullptr, true);
    for (int i = 0; i < 3; ++i) ui.center(top + 32 + 40 * i, lines[2 + i]);
  } else if (phase != BattlePhase::Fled)
    summary(48, ui.dialogue(208, nullptr, true), ui.w - 108);
}
void PokemonBattleActivity::paint() {
  if (view == View::Result || view == View::Gift)
    result();
  else if (view == View::Moves || view == View::Menu) {
    int top = ui.h - 280;
    arena(top);
    commands(top);
  } else
    picker();
  ui.footer(tr(STR_SELECT), view != View::Result && view != View::Gift);
}
}  // namespace pokemon
#endif
