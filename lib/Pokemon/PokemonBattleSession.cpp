#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)
#include "PokemonBattleSession.h"

#include <algorithm>

#include "PokemonGame.h"
#include "PokemonTrainers.h"

namespace pokemon {
namespace {
void loadMoves(BattleCombatant& fighter, const GymTeamMember& member) {
  for (uint8_t i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    auto id = member.moves[i];
    if (auto* move = moveData(id)) fighter.moves[i] = {id, move->pp};
  }
}

void copyCondition(PokemonRecord& p, const BattleCombatant& f) {
  p.hp = f.currentHp;
  p.status = f.status == Ailment::Confusion ? Ailment::None : f.status;
  p.statusTurns = p.status == Ailment::Sleep ? f.statusTurns : 0;
}

bool usable(const BattleCombatant& f, uint8_t slot) {
  return slot < BATTLE_MOVE_SLOTS && f.moves[slot].moveId && f.moves[slot].currentPp &&
         !(f.disableTurnsRemaining && slot == f.disabledMoveSlot);
}

bool escapeEvent(BattleLogEvent event) {
  return event == BattleLogEvent::Teleported || event == BattleLogEvent::ForcedSwitch;
}

void recover(PokemonState& s) {
  s.gauntletRound = 0;
  healParty(s.party);
  // The cave is a separate Fly destination near Cerulean, outside the main path.
  uint8_t town = s.map.area == MAP_CERULEAN_CAVE ? MAP_CERULEAN_CITY : s.map.area;
  while (town && !kantoArea(town)->isTown) --town;
  bool arrived = false;
  flyToMapArea(s.map, town, s.battleProgress, arrived);
}

struct Supply {
  BagItem item;
  uint8_t count;
};
struct VictorySupplies {
  uint8_t lastGym;
  Supply items[3];
};
constexpr VictorySupplies VICTORY_SUPPLIES[] = {
    {2, {{BagItem::PokeBall, 3}, {BagItem::Potion, 2}}},
    {3, {{BagItem::PokeBall, 3}, {BagItem::SuperPotion, 2}}},
    {6, {{BagItem::GreatBall, 3}, {BagItem::SuperPotion, 2}}},
    {8, {{BagItem::UltraBall, 3}, {BagItem::HyperPotion, 2}, {BagItem::FullRestore, 1}}},
    {CHAMPION_GYM_INDEX, {{BagItem::UltraBall, 2}, {BagItem::FullRestore, 2}}},
};

void awardSupplies(PokemonBag& bag, uint8_t gym, std::array<BattleReward, 3>& rewards) {
  rewards = {};
  for (const auto& prize : VICTORY_SUPPLIES) {
    if (gym > prize.lastGym) continue;
    size_t out = 0;
    for (const auto& supply : prize.items) {
      if (!supply.count) continue;
      const uint8_t id = static_cast<uint8_t>(supply.item);
      const uint8_t before = bag.counts[id];
      addToBag(bag, id, supply.count);
      const uint8_t added = bag.counts[id] > before ? bag.counts[id] - before : 0;
      if (added && out < rewards.size()) rewards[out++] = {id, added};
    }
    return;
  }
}

void awardRoadSupply(PokemonBag& bag, uint8_t progress, uint8_t pick, std::array<BattleReward, 3>& rewards) {
  rewards = {};
  static constexpr BagItem table[4][3] = {
      {BagItem::PokeBall, BagItem::Potion, BagItem::Revive},
      {BagItem::GreatBall, BagItem::SuperPotion, BagItem::Revive},
      {BagItem::UltraBall, BagItem::HyperPotion, BagItem::Revive},
      {BagItem::UltraBall, BagItem::FullRestore, BagItem::Revive},
  };
  const uint8_t tier = progress >= 8 ? 3 : progress >= 6 ? 2 : progress >= 3 ? 1 : 0;
  const uint8_t id = static_cast<uint8_t>(table[tier][pick % 3]);
  const uint8_t before = bag.counts[id];
  addToBag(bag, id, 1);
  if (bag.counts[id] > before) rewards[0] = {id, static_cast<uint8_t>(bag.counts[id] - before)};
}
}  // namespace

uint16_t victoryShare(uint8_t foeLevel, uint8_t fighterLevel, bool trainer, uint8_t participants) {
  if (!participants || !foeLevel) return 0;
  const auto raw = battleVictoryXp(foeLevel, fighterLevel);
  // Keep the trainer factor and split exact until the final rounding.
  const uint32_t denominator = 200U * participants;
  return std::max<uint32_t>(1, (raw * 85U * (trainer ? 3U : 2U) + denominator / 2) / denominator);
}

uint8_t PokemonBattleSession::firstAble() const {
  for (uint8_t i = 0; i < s.party.count; ++i)
    if (s.party.members[i].hp) return i;
  return s.party.count;
}

bool PokemonBattleSession::available() const {
  return !active && b.kind == BattleKind::None && firstAble() < s.party.count;
}

void PokemonBattleSession::sendPlayer(uint8_t slot) {
  b.playerSlot = slot;
  b.participants |= 1U << slot;
  auto& f = b.player;
  f = {};
  const auto& p = s.party.members[slot];
  f.speciesId = p.speciesId;
  f.level = p.level;
  f.iv = p.iv;
  f.currentHp = p.hp;
  f.maxHp = recordMaxHp(p);
  f.moves = p.moves;
  f.status = p.status;
  f.statusTurns = p.statusTurns;
  if (s.battleProgress >= 1) f.badgeBoostMask |= BADGE_BOOST_ATTACK;
  if (s.battleProgress >= 3) f.badgeBoostMask |= BADGE_BOOST_SPEED;
  if (s.battleProgress >= 5) f.badgeBoostMask |= BADGE_BOOST_DEFENSE;
  if (s.battleProgress >= 7) f.badgeBoostMask |= BADGE_BOOST_SPECIAL;
  b.opponent.trappedTurnsRemaining = 0;
}

void PokemonBattleSession::sendOpponent() {
  auto& f = b.opponent;
  f = {};
  const auto& member = b.team[b.foeSlot];
  f.speciesId = member.speciesId;
  f.level = member.level;
  f.maxHp = f.currentHp = battleMaxHp(baseStatsFor(member.speciesId)->hp, f.level);
  loadMoves(f, member);
  f.aiSkill = b.kind == BattleKind::League ? 3 : b.kind == BattleKind::Road ? 1 : 0;
  markSpecies(s.seen, f.speciesId);
}

void PokemonBattleSession::begin(BattleKind kind) {
  lastRewards_ = {};
  lastGift_ = {};
  b.kind = kind;
  sendPlayer(firstAble());
  sendOpponent();
  active = true;
}

bool PokemonBattleSession::startWild(uint8_t slot, const RandomSource& rng) {
  if (!available() || s.gauntletRound || slot >= s.wildCount || !rng.below) return false;
  const auto wild = s.wild[slot];
  if (!speciesData(wild.speciesId) || !wild.level || wild.level > 100) return false;
  clearSavedBattle(b);
  b.foeCount = 1;
  b.wildGender = wild.gender;
  auto& member = b.team[0];
  member.speciesId = wild.speciesId;
  member.level = wild.level;
  std::array<uint8_t, BATTLE_MOVE_SLOTS> pp{};
  defaultMovesetForLevel(wild.speciesId, wild.level, member.moves, pp);
  dismissWildEncounter(s, slot);
  begin(BattleKind::Wild);
  auto& foe = b.opponent;
  rollIvSet(rng, foe.iv);
  foe.maxHp = foe.currentHp = battleMaxHp(baseStatsFor(foe.speciesId)->hp, foe.level, foe.iv[0]);
  return true;
}

bool PokemonBattleSession::startRoadTrainer(uint8_t slot) {
  if (!available() || s.gauntletRound || slot >= s.trainerCount) return false;
  const uint8_t trainerId = s.trainers[slot].trainerId;
  clearSavedBattle(b);
  b.trainerId = trainerId;
  b.foeCount = buildTrainerTeam(s.trainers[slot], b.team);
  if (!b.foeCount) return false;
  dismissRoadTrainer(s, slot);
  begin(BattleKind::Road);
  return true;
}

bool PokemonBattleSession::startSilphCo() {
  if (!available() || !silphCoAvailable(s)) return false;
  clearSavedBattle(b);
  b.trainerId = SILPH_CO_TRAINER_ID;
  b.foeCount = buildSilphCoTeam(b.team);
  if (!b.foeCount) return false;
  begin(BattleKind::Road);
  return true;
}

bool PokemonBattleSession::startLeague(uint8_t gym) {
  const auto roster = gymTeamFor(gym);
  const auto* area = kantoArea(s.map.area);
  if (!available() || roster.empty() || !area) return false;
  if (gym <= GYM_TOWN_COUNT) {
    if (area->gymIndex != gym || s.gauntletRound) return false;
    if (gym == 6 && s.battleProgress < 6 && silphCoAvailable(s)) return false;
    if (s.battleProgress < CHAMPION_GYM_INDEX && gym != s.battleProgress + 1) return false;
  } else if (s.map.area != MAP_INDIGO_PLATEAU || s.battleProgress < GYM_TOWN_COUNT ||
             gym != MAP_LEAGUE_GYM_INDEX + s.gauntletRound)
    return false;
  clearSavedBattle(b);
  b.gymIndex = gym;
  b.foeCount = roster.size();
  for (uint8_t i = 0; i < b.foeCount; ++i) {
    const bool last = gym == CHAMPION_GYM_INDEX && i + 1 == b.foeCount;
    b.team[i] = last ? championFinalSlotFor(s.starterSpeciesId) : roster[i];
    b.team[i].level = gymTeamLevel(gym, i, s.battleProgress);
  }
  begin(BattleKind::League);
  return true;
}

BattlePhase PokemonBattleSession::phase() const {
  if (!active || b.kind == BattleKind::None) return BattlePhase::Inactive;
  return b.player.currentHp ? BattlePhase::AwaitingAction : BattlePhase::MustSwitch;
}

bool PokemonBattleSession::pause() {
  if (phase() == BattlePhase::Inactive) return false;
  active = false;
  return true;
}

bool PokemonBattleSession::resume() {
  if (active || b.kind == BattleKind::None || b.playerSlot >= s.party.count || b.foeSlot >= b.foeCount ||
      b.foeCount > MAX_GYM_TEAM_SIZE || b.player.realSpeciesId() != s.party.members[b.playerSlot].speciesId ||
      !b.opponent.currentHp || b.opponent.realSpeciesId() != b.team[b.foeSlot].speciesId ||
      firstAble() == s.party.count)
    return false;
  active = true;
  return true;
}

void PokemonBattleSession::syncParty() {
  auto& p = s.party.members[b.playerSlot];
  const auto& f = b.player;
  copyCondition(p, f);

  for (size_t i = 0; i < p.moves.size(); ++i) {
    if (p.moves[i].moveId) p.moves[i].currentPp = f.permanentPp(i);
  }
}

void PokemonBattleSession::awardXp() {
  uint8_t count = 0;
  for (uint8_t i = 0; i < s.party.count; ++i)
    if (b.participants & (1U << i)) ++count;
  for (uint8_t i = 0; i < s.party.count; ++i) {
    if (!(b.participants & (1U << i))) continue;
    const auto& p = s.party.members[i];
    grantPartyXp(s, i, victoryShare(b.opponent.level, p.level, b.kind != BattleKind::Wild, count));
  }
}

BattleStep PokemonBattleSession::finish(BattlePhase result, const BattleTurnResult& turn, const RandomSource* rng) {
  lastRewards_ = {};
  lastGift_ = {};
  if (result == BattlePhase::Lost) recover(s);
  if (result == BattlePhase::Won && b.kind == BattleKind::Road) {
    if (b.trainerId == SILPH_CO_TRAINER_ID) {
      s.defeatedTrainers |= (uint64_t{1} << SILPH_CO_TRAINER_ID);
      const uint8_t id = static_cast<uint8_t>(BagItem::MasterBall);
      const uint8_t before = s.bag.counts[id];
      addToBag(s.bag, id, 1);
      if (s.bag.counts[id] > before) lastRewards_[0] = {id, 1};
    } else {
      if (b.trainerId != REMATCH_TRAINER_ID && b.trainerId < kantoTrainerCount()) {
        s.defeatedTrainers |= (uint64_t{1} << b.trainerId);
      }
      const uint8_t pick = b.trainerId != REMATCH_TRAINER_ID ? b.trainerId : b.team[0].speciesId;
      awardRoadSupply(s.bag, s.battleProgress, pick, lastRewards_);
    }
  }
  if (result == BattlePhase::Won && b.kind == BattleKind::League) {
    s.battleProgress = std::max(s.battleProgress, b.gymIndex);
    awardSupplies(s.bag, b.gymIndex, lastRewards_);
    // Pokemon Yellow gifts: Route 24 boy gives Charmander (Lv10) after Misty;
    // Officer Jenny gives Squirtle (Lv10) in Vermilion after Lt. Surge.
    const uint16_t postGymGift = b.gymIndex == 2 ? 4 : b.gymIndex == 3 ? 7 : 0;
    if (postGymGift && rng) {
      const auto claimed = grantGiftPokemon(s, postGymGift, 10, *rng);
      if (claimed.speciesId) lastGift_ = {claimed.speciesId, claimed.level, claimed.joinedParty};
    }
    if (b.gymIndex >= MAP_LEAGUE_GYM_INDEX) {
      s.gauntletRound = b.gymIndex == CHAMPION_GYM_INDEX ? 0 : s.gauntletRound + 1;
      if (b.gymIndex == CHAMPION_GYM_INDEX) healParty(s.party);
    } else {
      const uint8_t areaBefore = s.map.area;
      const bool wasCamping = s.map.camping;
      if (applyBankedStepsAfterGymWin(s.map, s.battleProgress).arrivedInTown) healParty(s.party);
      if (!wasCamping && s.map.area != areaBefore && mapAllowsRoadTrainers(s.map.area)) {
        queueMilestoneTrainers(s, s.map.area, 0, s.map.steps);
      }
    }
  }
  clearSavedBattle(b);
  active = false;
  return {turn, result, true};
}

BattleStep PokemonBattleSession::afterTurn(const BattleTurnResult& turn, const RandomSource& rng) {
  syncParty();
  if (b.kind == BattleKind::Wild && (escapeEvent(turn.player.event) || escapeEvent(turn.opponent.event)) &&
      b.player.currentHp && b.opponent.currentHp)
    return finish(BattlePhase::Fled, turn, &rng);
  // Recoil can faint the last fighter and the final foe together. Keep the XP,
  // then recover before advancing a roster or granting a badge.
  if (!b.opponent.currentHp) awardXp();
  if (firstAble() == s.party.count) return finish(BattlePhase::Lost, turn, &rng);
  if (!b.opponent.currentHp) {
    if (++b.foeSlot == b.foeCount) return finish(BattlePhase::Won, turn, &rng);
    b.participants = b.player.currentHp ? 1U << b.playerSlot : 0;
    sendOpponent();
  }
  return {turn, phase(), true};
}

BattleStep PokemonBattleSession::useMove(uint8_t slot, const RandomSource& rng) {
  if (phase() != BattlePhase::AwaitingAction || !rng.below) return {};
  const auto& f = b.player;
  const auto forced = f.bideTurnsRemaining ? BIDE_MOVE_ID : f.forcedMoveId;
  bool canChoose = false;
  for (uint8_t i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
    if (forced && f.moves[i].moveId == forced) {
      slot = i;
      break;
    }
    if (usable(f, i)) canChoose = true;
  }
  if (!forced) {
    if (!canChoose)
      slot = BATTLE_MOVE_SLOTS;
    else if (!usable(f, slot))
      return {};
  }
  return afterTurn(stepBattle(b.player, b.opponent, slot, rng, b.kind == BattleKind::Wild), rng);
}

BattleStep PokemonBattleSession::switchPokemon(uint8_t slot, const RandomSource& rng) {
  if (phase() == BattlePhase::Inactive || slot >= s.party.count || slot == b.playerSlot || !s.party.members[slot].hp ||
      !rng.below)
    return {};
  const bool forced = phase() == BattlePhase::MustSwitch;
  sendPlayer(slot);
  if (forced) return {{}, phase(), true};
  return afterTurn(stepOpponentOnlyTurn(b.player, b.opponent, rng), rng);
}

BattleStep PokemonBattleSession::useItem(BagItem item, uint8_t slot, const RandomSource& rng) {
  if (phase() != BattlePhase::AwaitingAction || slot >= s.party.count || !rng.below) return {};
  if (!applyMedicine(s, item, slot, slot == b.playerSlot ? &b.player : nullptr)) return {};
  return afterTurn(stepOpponentOnlyTurn(b.player, b.opponent, rng), rng);
}

BattleStep PokemonBattleSession::throwBall(BagItem item, const RandomSource& rng) {
  if (phase() != BattlePhase::AwaitingAction || b.kind != BattleKind::Wild || !rng.below || item < BagItem::PokeBall ||
      item > BagItem::MasterBall || !s.bag[item])
    return {};
  const bool toParty = s.party.count < PARTY_SIZE;
  if (!toParty && s.box.count >= BOX_SIZE) return {};
  --s.bag[item];
  const auto ball = static_cast<BallKind>(static_cast<uint8_t>(item) - static_cast<uint8_t>(BagItem::PokeBall));
  auto& foe = b.opponent;
  if (!attemptCatch(foe, ball, rng)) return afterTurn(stepOpponentOnlyTurn(b.player, foe, rng), rng);
  awardXp();
  auto& p = toParty ? s.party.members[s.party.count++] : s.box.members[s.box.count++];
  p = {};
  p.speciesId = foe.realSpeciesId();
  p.gender = b.wildGender;
  p.level = foe.level;
  p.totalXp = xpRequired(p.level);
  p.iv = foe.iv;
  if (toParty) {
    copyCondition(p, foe);
    for (uint8_t i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
      const auto id = b.team[0].moves[i];
      if (!id) continue;
      p.moves[i] = {id, foe.permanentPp(i)};
    }
  } else {
    // Authentic Gen 1 PC Box auto-heals HP, status, and PP on deposit.
    p.hp = recordMaxHp(p);
    p.status = Ailment::None;
    p.statusTurns = 0;
    for (uint8_t i = 0; i < BATTLE_MOVE_SLOTS; ++i) {
      const auto id = b.team[0].moves[i];
      if (const auto* data = moveData(id)) p.moves[i] = {id, data->pp};
    }
  }
  markSpecies(s.caught, p.speciesId);
  if (const auto* sp = speciesData(p.speciesId); sp && sp->acquisition == Acquisition::Legendary) {
    for (uint8_t i = s.wildCount; i > 0; --i) {
      if (s.wild[i - 1].speciesId == p.speciesId) dismissWildEncounter(s, i - 1);
    }
  }
  return finish(BattlePhase::Caught);
}

BattleStep PokemonBattleSession::run(const RandomSource& rng) {
  if (phase() != BattlePhase::AwaitingAction || b.kind != BattleKind::Wild || !rng.below) return {};
  if (attemptRun(b.player, b.opponent, b.runAttempts, rng)) return finish(BattlePhase::Fled);
  ++b.runAttempts;
  return afterTurn(stepOpponentOnlyTurn(b.player, b.opponent, rng), rng);
}
}  // namespace pokemon
#endif
