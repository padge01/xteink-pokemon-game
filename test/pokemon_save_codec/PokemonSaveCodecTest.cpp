#include <Memory/Memory.h>
#include <PokemonBattleSession.h>
#include <PokemonGame.h>
#include <PokemonSaveBytes.h>
#include <PokemonSaveCodec.h>
#include <gtest/gtest.h>

namespace pokemon {
namespace {
struct PokemonSaveCodecTest : testing::Test {
  std::unique_ptr<PokemonState> state = makeUniqueNoThrow<PokemonState>();
  std::unique_ptr<PokemonState> loaded = makeUniqueNoThrow<PokemonState>();
  std::array<uint8_t, MAX_SAVE_BYTES> data{};
  RandomSource rng{nullptr, [](void*, uint32_t) { return 0U; }};
  uint32_t seed = 0;
  SaveHeader header;
  size_t encode() { return encodeSave(*state, 0x89abcdef, 0x12345678, data.data(), data.size()); }
  bool decode(size_t n) { return decodeSave(data.data(), n, *loaded, seed, header); }
  void SetUp() override { ASSERT_TRUE(state && loaded); }
};

TEST_F(PokemonSaveCodecTest, EmptyAndBankedAreCompact) {
  for (auto minutes : {0U, 98765U}) {
    state->bankedMinutes = minutes;
    auto n = encode();
    ASSERT_LT(n, 256U);
    ASSERT_TRUE(decode(n));
    EXPECT_EQ(loaded->bankedMinutes, minutes);
    EXPECT_EQ(loaded->party.count, 0);
    EXPECT_EQ(header.generation, 0x12345678U);
    EXPECT_EQ(seed, 0x89abcdefU);
    EXPECT_EQ(data[6], 0x78);
    EXPECT_EQ(encodeSave(*state, 1, 1, data.data(), n - 1), 0U);
  }
}
TEST_F(PokemonSaveCodecTest, FullCollectionAndBattle) {
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 7, rng, "Aqua"));
  ASSERT_TRUE(applyCreditedMinutes(s, 240, rng));
  while (s.party.count < PARTY_SIZE) s.party.members[s.party.count++] = s.party.members[0];
  for (uint16_t id = 1; id <= BOX_SIZE; ++id) {
    ASSERT_TRUE(createRecord(s.box.members[s.box.count++], id, 100, rng));
    markSpecies(s.caught, id);
    markSpecies(s.seen, id);
  }
  s.box.members[0].pendingMoves = 1U << 4;
  PokemonBattleSession session(s);
  s.trainers[0] = {1234, TrainerClass::Ace, 68};
  ASSERT_TRUE(session.startRoadTrainer(0));
  auto& b = s.savedBattle;
  b.player.attackStage = -3;
  b.opponent.seeded = true;
  b.opponent.lastPhysicalDamageTaken = 32;
  b.participants = 0x3f;
  b.player.moves[0] = {19, 0};
  s.party.members[0].moves[0] = {19, 0};
  b.player.forcedMoveId = 19;
  b.player.forcedTurnsRemaining = 1;
  b.player.invulnerable = true;
  ASSERT_TRUE(session.pause());
  auto n = encode();
  ASSERT_TRUE(decode(n));
  EXPECT_EQ(loaded->savedBattle.player.attackStage, -3);
  EXPECT_EQ(loaded->savedBattle.player.forcedMoveId, 19);
  EXPECT_TRUE(loaded->savedBattle.player.invulnerable);
  EXPECT_EQ(loaded->savedBattle.opponent.lastPhysicalDamageTaken, 32);
  EXPECT_TRUE(loaded->savedBattle.opponent.seeded);
  EXPECT_EQ(loaded->savedBattle.team[2].speciesId, b.team[2].speciesId);
  EXPECT_EQ(loaded->savedBattle.participants, 63);
  EXPECT_EQ(loaded->box.members[150].speciesId, 151);
  EXPECT_EQ(loaded->box.members[0].pendingMoves, 16);
  EXPECT_STREQ(loaded->party.members[0].nickname, "Aqua");
  EXPECT_EQ(loaded->caught, s.caught);
  EXPECT_EQ(loaded->bag.counts, s.bag.counts);
  EXPECT_EQ(loaded->map.steps, s.map.steps);
  EXPECT_EQ(loaded->wildCount, s.wildCount);
  EXPECT_EQ(loaded->trainers[0].seed, s.trainers[0].seed);
  PokemonBattleSession restored(*loaded);
  EXPECT_TRUE(restored.resume());
}
TEST_F(PokemonSaveCodecTest, TruncationAndCorruptionAcrossEnvelope) {
  auto n = encode();
  ASSERT_GT(n, 0U);
  for (size_t i = 0; i < n; ++i) {
    EXPECT_FALSE(decode(i));
    data[i] ^= 1;
    EXPECT_FALSE(decode(n));
    data[i] ^= 1;
  }
  EXPECT_FALSE(decode(n + 1));
}
TEST_F(PokemonSaveCodecTest, RejectsInvalidFieldsEvenWithMatchingCrc) {
  ASSERT_TRUE(startNewGame(*state, 1, rng));
  auto n = encode();
  ASSERT_GT(n, 0U);
  // Offset 175 is the party count. The record follows immediately.
  for (size_t offset : {0, 4, 34, 40, 79, 175, 176, 178, 180, 182, 183, 184, 186, 191, 192, 199, 233, 234}) {
    encode();
    data[offset] = 255;
    save::write32(data.data() + 14, save::crc32(data.data() + 18, n - 18, save::crc32(data.data(), 14)));
    EXPECT_FALSE(decode(n)) << offset;
  }
}
TEST_F(PokemonSaveCodecTest, RejectsBrokenQueuesAndBattleReferences) {
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 25, rng));
  s.wildCount = 5;
  EXPECT_FALSE(encode());
  s.wildCount = 1;
  s.wild[0] = {19, 5, Gender::Female};
  PokemonBattleSession battle(s);
  ASSERT_TRUE(battle.startWild(0, rng));
  ASSERT_TRUE(encode());
  auto& b = s.savedBattle;
  b.foeSlot = 1;
  EXPECT_FALSE(encode());
  b.foeSlot = 0;
  b.participants = 128;
  EXPECT_FALSE(encode());
  b.participants = 1;
  b.player.disabledMoveSlot = 4;
  EXPECT_FALSE(encode());
  b.player.disabledMoveSlot = 0;
  b.opponent.currentHp = 0;
  EXPECT_FALSE(encode());
}
TEST_F(PokemonSaveCodecTest, RejectsGauntletRoundAwayFromIndigoPlateau) {
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 4, rng));
  s.battleProgress = GYM_TOWN_COUNT + 1;
  s.gauntletRound = 1;
  s.map.area = 0;
  s.map.highestUnlockedArea = 0;
  EXPECT_FALSE(encode());
  s.map.highestUnlockedArea = MAP_INDIGO_PLATEAU;
  s.map.area = MAP_INDIGO_PLATEAU;
  EXPECT_GT(encode(), 0U);
}
}  // namespace
}  // namespace pokemon
