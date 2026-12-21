#include <Arduino.h>
#include <HalStorage.h>
#include <Memory.h>
#include <PokemonGame.h>
#include <PokemonHooks.h>
#include <PokemonService.h>
#include <gtest/gtest.h>

#include <fstream>

#include "activities/pokemon/PokemonScreen.h"

namespace pokemon {
namespace {
struct PokemonServiceTest : testing::Test {
  PokemonService service{42};
  void SetUp() override { Storage = {}; }
  void TearDown() override { EXPECT_FALSE(Storage.open); }
  void legacy() {
    std::ifstream file(LEGACY_FIXTURE, std::ios::binary);
    auto& a = Storage.files["/.crosspoint/pokemon-a.bin"];
    a.assign(std::istreambuf_iterator<char>(file), {});
    ASSERT_EQ(a.size(), 192U);
    Storage.files["/.crosspoint/pokemon-b.bin"] = a;
  }
};
TEST_F(PokemonServiceTest, IdenticalReaderHooksAcrossFormatsAndWrap) {
  ASSERT_TRUE(pokemonService().startNewGame(1));
  const unsigned initialWrites = Storage.writes;
  testMillis = UINT32_MAX - 30000;
  unsigned sessions = 0;
  for (auto path : {"book.epub", "book.txt", "book.xtc"}) {
    PokemonHooks::onReaderEnter(path);
    PokemonHooks::onReaderPageTurn(true);
    testMillis += 60000;
    PokemonHooks::onReaderPageTurn(false);
    testMillis += 60000;
    PokemonHooks::onReaderPoll();
    PokemonHooks::onReaderFlush();
    PokemonHooks::onBeforeSleep();
    PokemonHooks::onReaderExit();
    ++sessions;
    ASSERT_TRUE(pokemonService().state());
    EXPECT_EQ(pokemonService().state()->readingMinutes, sessions * 2);
    EXPECT_GT(Storage.writes, initialWrites);
  }
}
TEST_F(PokemonServiceTest, SleepCardIgnoresOptInWithoutStarter) {
  GfxRenderer renderer;
  EXPECT_FALSE(PokemonHooks::tryRenderSleepCard(renderer));
  ASSERT_TRUE(PokemonStore::setSleepCardEnabled(true));
  EXPECT_FALSE(PokemonHooks::tryRenderSleepCard(renderer));
  EXPECT_EQ(Storage.writes, 1U);
}
TEST_F(PokemonServiceTest, PreStarterReadingDoesNotBankOrWriteAndActiveReadingPersistsRecap) {
  service.onReaderEnter(0);
  service.onReaderPageTurn(0);
  ASSERT_TRUE(service.onReaderExit(30000));
  EXPECT_EQ(Storage.writes, 0U);
  service.onReaderEnter(100000);
  service.onReaderPageTurn(100000);
  ASSERT_TRUE(service.onBeforeSleep(310000));
  ASSERT_TRUE(service.onReaderExit(999999));
  EXPECT_EQ(Storage.writes, 0U);
  PokemonService reboot(9);
  EXPECT_FALSE(reboot.hasActiveSave());
  ASSERT_TRUE(reboot.state());
  EXPECT_EQ(reboot.state()->bankedMinutes, 0U);
  ASSERT_TRUE(reboot.startNewGame(1, "Seed"));
  EXPECT_EQ(reboot.state()->bankedMinutes, 0U);
  EXPECT_EQ(reboot.state()->readingMinutes, 0U);
  EXPECT_EQ(reboot.state()->party.members[0].totalXp, xpRequired(5));
  EXPECT_FALSE(reboot.startNewGame(7));
  EXPECT_EQ(Storage.writes, 1U);
}
TEST_F(PokemonServiceTest, FailedFlushRetriesWithoutCreditReplay) {
  ASSERT_TRUE(service.startNewGame(4));
  service.onReaderEnter(1);
  service.onReaderPageTurn(1);
  Storage.limit = 40;
  EXPECT_FALSE(service.onBeforeSleep(600001));
  EXPECT_TRUE(service.dirty());
  EXPECT_EQ(service.state()->readingMinutes, 5U);
  Storage.limit = SIZE_MAX;
  ASSERT_TRUE(service.onReaderExit(700001));
  EXPECT_FALSE(service.dirty());
  PokemonService reboot(1);
  ASSERT_TRUE(reboot.hasActiveSave());
  EXPECT_EQ(reboot.state()->readingMinutes, 5U);
  // Reading recap persists across sleep/reboot until Hub clears it!
  EXPECT_EQ(reboot.recentReadingMinutes(), 5U);
  EXPECT_EQ(reboot.recentReadingXp(), 7U);
}
TEST_F(PokemonServiceTest, FailedBeforeSleepRetriesViaFlushWithoutDoubleCredit) {
  ASSERT_TRUE(service.startNewGame(1));
  service.onReaderEnter(0);
  service.onReaderPageTurn(0);
  Storage.failSync = true;
  EXPECT_FALSE(service.onBeforeSleep(240000));
  EXPECT_TRUE(service.dirty());
  EXPECT_EQ(service.state()->readingMinutes, 4U);
  Storage.failSync = false;
  ASSERT_TRUE(service.flush());
  EXPECT_FALSE(service.dirty());
  EXPECT_EQ(service.state()->readingMinutes, 4U);
  PokemonService reboot(2);
  ASSERT_TRUE(reboot.hasActiveSave());
  EXPECT_EQ(reboot.state()->readingMinutes, 4U);
}
TEST_F(PokemonServiceTest, UnavailableAtEntryRetainsCreditUntilLoad) {
  ASSERT_TRUE(service.startNewGame(4));
  Storage.online = false;
  PokemonService reboot(1);
  reboot.onReaderEnter(10);
  reboot.onReaderPageTurn(10);
  EXPECT_FALSE(reboot.onReaderExit(120010));
  Storage.online = true;
  ASSERT_TRUE(reboot.flush());
  ASSERT_TRUE(reboot.hasActiveSave());
  EXPECT_EQ(reboot.state()->readingMinutes, 2U);
}
TEST_F(PokemonServiceTest, ImportRetryAndNewerSaveWin) {
  legacy();
  auto originals = Storage.files;
  EXPECT_TRUE(service.hasLegacySave());
  LegacySavePreview preview;
  ASSERT_TRUE(service.peekLegacySave(preview));
  EXPECT_EQ(preview.leadSpeciesId, 7);
  EXPECT_EQ(Storage.writes, 0U);
  Storage.corruptWrite = true;
  EXPECT_FALSE(service.importLegacySave());
  ASSERT_TRUE(service.state());
  const auto iv = service.state()->party.members[0].iv;
  Storage.corruptWrite = false;
  ASSERT_TRUE(service.importLegacySave());
  EXPECT_EQ(service.state()->party.members[0].iv, iv);
  EXPECT_EQ(service.state()->party.count, 1);
  service.onReaderEnter(0);
  service.onReaderPageTurn(0);
  ASSERT_TRUE(service.onReaderExit(120000));
  PokemonService reboot(7);
  EXPECT_FALSE(reboot.hasLegacySave());
  EXPECT_FALSE(reboot.importLegacySave());
  EXPECT_EQ(reboot.state()->readingMinutes, 2U);
  for (auto& file : originals) EXPECT_EQ(Storage.files.at(file.first), file.second);
}
TEST_F(PokemonServiceTest, NewGameTakesPrecedenceOverLegacy) {
  legacy();
  ASSERT_TRUE(service.startNewGame(25));
  PokemonService reboot(9);
  EXPECT_FALSE(reboot.importLegacySave());
  ASSERT_TRUE(reboot.state());
  EXPECT_EQ(reboot.state()->starterSpeciesId, 25);
  EXPECT_EQ(Storage.writes, 1U);
}
TEST_F(PokemonServiceTest, LeavingCampPersists) {
  ASSERT_TRUE(service.startNewGame(4));
  ASSERT_TRUE(service.toggleCamp());
  ASSERT_TRUE(service.flush());
  ASSERT_TRUE(service.toggleCamp());
  ASSERT_TRUE(service.dirty());
  ASSERT_TRUE(service.flush());
  PokemonService reboot(7);
  ASSERT_TRUE(reboot.state());
  EXPECT_FALSE(reboot.state()->map.camping);
}
TEST_F(PokemonServiceTest, PauseReopenResumeAndForfeit) {
  ASSERT_TRUE(service.startNewGame(7));
  for (unsigned i = 0; i < 12; ++i) {
    service.onReaderEnter(i * 300000);
    service.onReaderPageTurn(i * 300000);
    ASSERT_TRUE(service.onReaderExit((i + 1) * 300000));
  }
  ASSERT_GT(service.state()->wildCount, 0);
  const auto count = service.pendingEventCount();
  ASSERT_TRUE(service.startWild(0));
  EXPECT_EQ(service.pendingEventCount(), count > 1 ? count - 1 : 1);
  ASSERT_TRUE(service.pauseBattle());
  const auto& before = service.state()->savedBattle;
  PokemonService reboot(1);
  ASSERT_TRUE(reboot.resumeBattle());
  EXPECT_EQ(reboot.state()->savedBattle.opponent.iv, before.opponent.iv);
  EXPECT_EQ(reboot.state()->savedBattle.opponent.speciesId, before.opponent.speciesId);
  EXPECT_FALSE(reboot.toggleCamp());
  EXPECT_FALSE(reboot.startWild(0));
  ASSERT_TRUE(service.resumeBattle());
  ASSERT_TRUE(service.useMove(0).accepted);
  ASSERT_TRUE(reboot.useMove(0).accepted);
  EXPECT_EQ(service.state()->savedBattle.opponent.currentHp, reboot.state()->savedBattle.opponent.currentHp);
  EXPECT_EQ(service.state()->party.members[0].hp, reboot.state()->party.members[0].hp);
  ASSERT_TRUE(reboot.forfeitBattle());
  ASSERT_TRUE(reboot.flush());
  PokemonService again(6);
  EXPECT_FALSE(again.resumeBattle());
  EXPECT_TRUE(again.toggleCamp());
}
TEST_F(PokemonServiceTest, ReleaseFromBoxPersistsAndWaitsForPausedBattle) {
  EXPECT_FALSE(service.releaseFromBox(0));
  PokemonStore store;
  auto state = makeUniqueNoThrow<PokemonState>();
  ASSERT_TRUE(state);
  uint32_t seed = 7;
  ASSERT_TRUE(store.load(*state, seed));
  RandomSource rng{nullptr, [](void*, uint32_t) { return 0U; }};
  ASSERT_TRUE(startNewGame(*state, 25, rng));
  for (uint16_t id : {19, 133}) {
    ASSERT_TRUE(createRecord(state->box.members[state->box.count++], id, 8, rng));
    markSpecies(state->seen, id);
    markSpecies(state->caught, id);
  }
  state->wild[0] = {16, 4, Gender::Male};
  state->wildCount = 1;
  ASSERT_TRUE(store.save(*state, seed));

  PokemonService game(3);
  ASSERT_TRUE(game.startWild(0));
  ASSERT_TRUE(game.pauseBattle());
  EXPECT_FALSE(game.releaseFromBox(0));
  ASSERT_TRUE(game.forfeitBattle());
  ASSERT_TRUE(game.flush());
  EXPECT_FALSE(game.releaseFromBox(2));
  EXPECT_FALSE(game.dirty());
  ASSERT_TRUE(game.releaseFromBox(0));
  EXPECT_TRUE(game.dirty());
  ASSERT_TRUE(game.flush());

  PokemonService reboot(4);
  ASSERT_TRUE(reboot.hasActiveSave());
  ASSERT_EQ(reboot.state()->box.count, 1);
  EXPECT_EQ(reboot.state()->box.members[0].speciesId, 133);
  EXPECT_TRUE(isSpeciesMarked(reboot.state()->seen, 19));
  EXPECT_TRUE(isSpeciesMarked(reboot.state()->caught, 19));
}
TEST_F(PokemonServiceTest, BadgeCountsActionableChoicesAndBothQueues) {
  PokemonStore store;
  auto state = makeUniqueNoThrow<PokemonState>();
  ASSERT_TRUE(state);
  uint32_t seed = 7;
  ASSERT_TRUE(store.load(*state, seed));
  RandomSource rng{nullptr, [](void*, uint32_t) { return 0U; }};
  ASSERT_TRUE(startNewGame(*state, 25, rng));
  state->bag.counts[3] = 1;
  state->wild[0] = {19, 5, Gender::Male};
  state->wildCount = 1;
  state->trainers[0] = {9, TrainerClass::Hiker, 10};
  state->trainerCount = 1;
  ASSERT_TRUE(createRecord(state->party.members[1], 1, 30, rng));
  state->party.count = 2;
  markSpecies(state->seen, 1);
  markSpecies(state->caught, 1);
  state->party.members[1].pendingMoves = 3;
  ASSERT_TRUE(store.save(*state, seed));
  EXPECT_EQ(service.pendingEventCount(), 5);
  ASSERT_TRUE(service.resolveMove(1, 4));
  ASSERT_TRUE(service.resolveMove(1, 4));
  EXPECT_EQ(service.pendingEventCount(), 4);
  ASSERT_TRUE(service.evolvePokemon(0, EvolutionItem::ThunderStone));
  EXPECT_EQ(service.pendingEventCount(), 3);
}
TEST_F(PokemonServiceTest, ReadingRecapTracksActiveReadingPersistsAndClears) {
  // Pre-starter reading does not accumulate recap.
  service.onReaderEnter(0);
  service.onReaderPageTurn(0);
  ASSERT_TRUE(service.onReaderExit(180000));
  EXPECT_EQ(service.recentReadingMinutes(), 0U);
  EXPECT_EQ(service.recentReadingXp(), 0U);

  ASSERT_TRUE(service.startNewGame(1));
  EXPECT_EQ(service.recentReadingMinutes(), 0U);
  EXPECT_EQ(service.recentReadingXp(), 0U);

  // First minute: 1 * 3 / 2 = 1 XP.
  service.onReaderEnter(200000);
  service.onReaderPageTurn(200000);
  ASSERT_TRUE(service.onReaderExit(260000));
  EXPECT_EQ(service.recentReadingMinutes(), 1U);
  EXPECT_EQ(service.recentReadingXp(), 1U);

  // Two more minutes -> 3m total -> 3 * 3 / 2 = 4 XP total.
  service.onReaderEnter(300000);
  service.onReaderPageTurn(300000);
  ASSERT_TRUE(service.onReaderExit(420000));
  EXPECT_EQ(service.recentReadingMinutes(), 3U);
  EXPECT_EQ(service.recentReadingXp(), 4U);

  service.clearReadingRecap();
  EXPECT_EQ(service.recentReadingMinutes(), 0U);
  EXPECT_EQ(service.recentReadingXp(), 0U);
  PokemonService reboot(8);
  ASSERT_TRUE(reboot.hasActiveSave());
  EXPECT_EQ(reboot.recentReadingMinutes(), 0U);
}
TEST_F(PokemonServiceTest, PendingEventCountIncludesPausedBattleAndRestInTown) {
  ASSERT_TRUE(service.startNewGame(4));
  EXPECT_EQ(service.pendingEventCount(), 0U);
  EXPECT_TRUE(service.restInTown());

  PokemonStore store;
  auto state = makeUniqueNoThrow<PokemonState>();
  ASSERT_TRUE(state);
  uint32_t seed = 7;
  ASSERT_TRUE(store.load(*state, seed));
  state->wild[0] = {19, 5, Gender::Male};
  state->wildCount = 1;
  state->party.members[0].hp = 1;
  ASSERT_TRUE(store.save(*state, seed));

  PokemonService game(3);
  EXPECT_EQ(game.pendingEventCount(), 1U);
  ASSERT_TRUE(game.startWild(0));
  EXPECT_EQ(game.state()->wildCount, 0U);
  ASSERT_TRUE(game.pauseBattle());
  EXPECT_EQ(game.pendingEventCount(), 1U);
  EXPECT_FALSE(game.restInTown());
  EXPECT_EQ(game.state()->party.members[0].hp, 1);

  ASSERT_TRUE(game.forfeitBattle());
  EXPECT_EQ(game.pendingEventCount(), 0U);
  EXPECT_TRUE(game.restInTown());
  EXPECT_EQ(game.state()->party.members[0].hp, recordMaxHp(game.state()->party.members[0]));
  EXPECT_EQ(game.lastRewards()[0].count, 0U);
  // Pending count includes undefeated Gym and waiting Town Gift.
  PokemonState* st = const_cast<PokemonState*>(game.state());
  st->map.area = st->map.highestUnlockedArea = 8;  // Cerulean City
  st->battleProgress = 1;
  EXPECT_EQ(game.pendingEventCount(), 2U);  // Misty Gym + Bulbasaur Gift
}
TEST_F(PokemonServiceTest, SwitchSlotFlushesBlocksOpenBattleAndResetsRecap) {
  ASSERT_TRUE(service.startNewGame(1));
  service.onReaderEnter(0);
  service.onReaderPageTurn(0);
  ASSERT_TRUE(service.onReaderExit(120000));
  EXPECT_EQ(service.recentReadingMinutes(), 2U);
  ASSERT_TRUE(service.switchSlot(1));
  EXPECT_EQ(PokemonStore::activeSlot(), 1U);
  EXPECT_EQ(service.recentReadingMinutes(), 0U);
  EXPECT_FALSE(service.hasActiveSave());
  ASSERT_TRUE(service.startNewGame(7));
  EXPECT_EQ(service.state()->starterSpeciesId, 7);
  // Active battle blocks switching slots.
  PokemonState* st = const_cast<PokemonState*>(service.state());
  st->wild[0] = {16, 4, Gender::Male};
  st->wildCount = 1;
  ASSERT_TRUE(service.startWild(0));
  EXPECT_FALSE(service.switchSlot(0));
  ASSERT_TRUE(service.pauseBattle());
  // Switching back to slot 0 restores starter 1 with its reading minutes.
  ASSERT_TRUE(service.switchSlot(0));
  EXPECT_EQ(PokemonStore::activeSlot(), 0U);
  ASSERT_TRUE(service.hasActiveSave());
  EXPECT_EQ(service.state()->starterSpeciesId, 1);
  EXPECT_EQ(service.state()->readingMinutes, 2U);
}
}  // namespace
}  // namespace pokemon
