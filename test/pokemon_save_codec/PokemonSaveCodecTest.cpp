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
  for (uint16_t i = 0; i < BOX_SIZE; ++i) {
    const uint16_t id = 1 + (i % KANTO_SPECIES_COUNT);
    ASSERT_TRUE(createRecord(s.box.members[s.box.count++], id, 100, rng));
    markSpecies(s.caught, id);
    markSpecies(s.seen, id);
  }
  s.box.members[0].pendingMoves = 1U << 4;
  s.defeatedTrainers = (uint64_t{1} << 0) | (uint64_t{1} << 41);
  PokemonBattleSession session(s);
  s.trainers[0] = {1234, TrainerClass::Ace, 68, REMATCH_TRAINER_ID};
  s.trainers[1] = {0, TrainerClass::RocketGrunt, 13, 13};
  s.trainerCount = 2;
  ASSERT_TRUE(session.startRoadTrainer(1));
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
  EXPECT_EQ(loaded->defeatedTrainers, s.defeatedTrainers);
  EXPECT_EQ(loaded->savedBattle.trainerId, 13);
  EXPECT_EQ(loaded->savedBattle.player.attackStage, -3);
  EXPECT_EQ(loaded->savedBattle.player.forcedMoveId, 19);
  EXPECT_TRUE(loaded->savedBattle.player.invulnerable);
  EXPECT_EQ(loaded->savedBattle.opponent.lastPhysicalDamageTaken, 32);
  EXPECT_TRUE(loaded->savedBattle.opponent.seeded);
  EXPECT_EQ(loaded->savedBattle.team[1].speciesId, b.team[1].speciesId);
  EXPECT_EQ(loaded->savedBattle.participants, 63);
  EXPECT_EQ(loaded->box.members[150].speciesId, 151);
  EXPECT_EQ(loaded->box.members[0].pendingMoves, 16);
  EXPECT_STREQ(loaded->party.members[0].nickname, "Aqua");
  EXPECT_EQ(loaded->caught, s.caught);
  EXPECT_EQ(loaded->bag.counts, s.bag.counts);
  EXPECT_EQ(loaded->map.steps, s.map.steps);
  EXPECT_EQ(loaded->wildCount, s.wildCount);
  EXPECT_EQ(loaded->trainers[0].seed, s.trainers[0].seed);
  EXPECT_EQ(loaded->trainers[0].trainerId, REMATCH_TRAINER_ID);
  PokemonBattleSession restored(*loaded);
  EXPECT_TRUE(restored.resume());
}
TEST_F(PokemonSaveCodecTest, DecodesLegacyV1PayloadAndRejectsFutureV3) {
  ASSERT_TRUE(startNewGame(*state, 4, rng, "Ember"));
  const auto n = encode();
  ASSERT_GT(n, 26U);
  // Build a valid PKSV v1 buffer by removing the 8-byte defeatedTrainers field right after wildCount/trainerCount.
  // In v2, the v1 payload is identical except version=1 and no defeatedTrainers uint64.
  std::vector<uint8_t> v1(data.begin(), data.begin() + n);
  v1[4] = 1;
  v1[5] = 0;
  // Find the defeatedTrainers position by encoding an empty state? Even simpler:
  // header(18) + rng(4)+banked(4)+reading(4)+starter(2)+progress(1)+gauntlet(1)+map(6)+seen(19)+caught(19)+bag(96)
  // + party(1 + 60) + box(1) + misses(3)+counts(2) = 18+4+4+4+2+1+1+6+19+19+96+61+1+5 = 241.
  const size_t defeatedOffset = n - 9;  // 8 bytes defeatedTrainers + 1 byte BattleKind::None
  ASSERT_EQ(v1[n - 1], static_cast<uint8_t>(BattleKind::None));
  v1.erase(v1.begin() + defeatedOffset, v1.begin() + defeatedOffset + 8);
  save::write32(v1.data() + 10, v1.size() - SAVE_HEADER_BYTES);
  save::write32(v1.data() + 14,
                save::crc32(v1.data() + SAVE_HEADER_BYTES, v1.size() - SAVE_HEADER_BYTES, save::crc32(v1.data(), 14)));
  ASSERT_TRUE(decodeSave(v1.data(), v1.size(), *loaded, seed, header));
  EXPECT_EQ(loaded->defeatedTrainers, 0U);
  EXPECT_STREQ(loaded->party.members[0].nickname, "Ember");
  // Reject future version 4.
  data[4] = 4;
  save::write32(data.data() + 14,
                save::crc32(data.data() + SAVE_HEADER_BYTES, n - SAVE_HEADER_BYTES, save::crc32(data.data(), 14)));
  EXPECT_FALSE(decode(n));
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
TEST_F(PokemonSaveCodecTest, MigratesV2MapStepsAndBankedStepsToV3) {
  auto& s = *state;
  ASSERT_TRUE(startNewGame(s, 1, rng));
  auto put16 = [&](size_t off, uint16_t v) {
    data[off] = static_cast<uint8_t>(v & 0xffU);
    data[off + 1] = static_cast<uint8_t>((v >> 8) & 0xffU);
  };
  // Encode a valid v3 save at Route 1 step 10, then rewrite header to v2 with old 50h step 80 (>45m limit).
  s.map = {1, 1, 10, 0, false};
  size_t n = encode();
  ASSERT_GT(n, 0U);
  // Payload offsets after 18-byte header: rng(4)+banked(4)+reading(4)+starter(2)+prog(1)+gauntlet(1)+area(1)+hi(1)=18
  // -> steps at 18+18=36.
  put16(4, 2);    // version = 2
  put16(36, 80);  // steps = 80 (valid on old 90-min Route 1, invalid on 45-min v3 without migration)
  save::write32(data.data() + 14, save::crc32(data.data() + 18, n - 18, save::crc32(data.data(), 14)));
  ASSERT_TRUE(decode(n));
  EXPECT_EQ(loaded->map.steps, 40U);

  // Also check Pewter bankedSteps > 30 cap migrates cleanly (e.g. old 100 banked -> halved & clamped to 30).
  s.map = {5, 5, 0, 10, false};
  n = encode();
  ASSERT_GT(n, 0U);
  put16(4, 2);
  put16(38, 100);  // bankedSteps at offset 38
  save::write32(data.data() + 14, save::crc32(data.data() + 18, n - 18, save::crc32(data.data(), 14)));
  ASSERT_TRUE(decode(n));
  EXPECT_EQ(loaded->map.bankedSteps, 30U);
}
}  // namespace
}  // namespace pokemon
