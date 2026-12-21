#include <Memory/Memory.h>
#include <PokemonGame.h>
#include <PokemonLegacyImport.h>
#include <PokemonSaveBytes.h>
#include <PokemonSaveCodec.h>
#include <gtest/gtest.h>

#include <fstream>
#include <vector>

namespace pokemon {
namespace {
struct PokemonLegacyImportTest : testing::Test {
  std::vector<uint8_t> data;
  std::unique_ptr<PokemonState> state = makeUniqueNoThrow<PokemonState>();
  LegacySavePreview p;
  RandomSource rng{nullptr, [](void*, uint32_t upper) { return upper - 1; }};
  void SetUp() override {
    ASSERT_TRUE(state);
    std::ifstream file(LEGACY_FIXTURE, std::ios::binary);
    data.assign(std::istreambuf_iterator<char>(file), {});
    ASSERT_EQ(data.size(), 192U);
  }
  bool peek() { return peekLegacySave(data.data(), data.size(), p); }
  bool convert() { return importLegacySave(data.data(), data.size(), *state, rng); }
  void seal() { save::write32(data.data() + data.size() - 4, save::crc32(data.data(), data.size() - 4)); }
  void expand(uint32_t count) {
    data.resize(144 + 48 * count);
    save::write32(data.data() + 16, count);
    save::write32(data.data() + 20, 116 + 48 * count);
    for (uint32_t i = 1; i < count; ++i) {
      auto* r = data.data() + 140 + 48 * i;
      std::memcpy(r, data.data() + 140, 48);
      save::write32(r, i + 1);
      r[12] = 1;
    }
    seal();
  }
};
TEST_F(PokemonLegacyImportTest, RealFixture) {
  ASSERT_TRUE(peek());
  EXPECT_EQ(p.leadSpeciesId, 7);
  EXPECT_EQ(p.leadLevel, 5);
  EXPECT_EQ(p.partyCount, 1);
  EXPECT_EQ(p.caughtCount, 1);
  EXPECT_EQ(p.lifetimeMinutes, 0U);
  ASSERT_TRUE(convert());
  const auto& lead = state->party.members[0];
  EXPECT_EQ(lead.gender, Gender::Female);
  EXPECT_EQ(lead.totalXp, 52);
  EXPECT_EQ(lead.hp, recordMaxHp(lead));
  EXPECT_EQ(lead.moves[0].moveId, 39);
  EXPECT_EQ(lead.moves[0].currentPp, moveData(39)->pp);
  EXPECT_EQ(state->bag[BagItem::PokeBall], 10);
  EXPECT_EQ(state->bag[BagItem::Potion], 2);
  EXPECT_EQ(state->map.area, 0);
  EXPECT_TRUE(validSaveState(*state));
}
TEST_F(PokemonLegacyImportTest, PartyOrderBoxAndEvolvedStarter) {
  expand(3);
  data[24] = 3;
  data[28] = 2;
  data[78] = 6;
  data[90] |= 128;
  data[109] |= 128;
  data[148] = 8;
  save::write32(data.data() + 128, 9999);
  save::write32(data.data() + 144, 999);
  save::write32(data.data() + 240, 231);
  data[250] = 'X';
  seal();
  ASSERT_TRUE(peek());
  EXPECT_EQ(p.partyCount, 2);
  EXPECT_EQ(p.caughtCount, 2);
  EXPECT_EQ(p.lifetimeMinutes, 9999U);
  ASSERT_TRUE(convert());
  EXPECT_EQ(state->readingMinutes, p.lifetimeMinutes);
  EXPECT_EQ(state->bag.counts[1], 6);
  EXPECT_EQ(state->starterSpeciesId, 7);
  EXPECT_EQ(state->box.count, 1);
  EXPECT_EQ(state->box.members[0].totalXp, 999);
  EXPECT_EQ(state->party.members[0].totalXp, 231);
  EXPECT_EQ(state->party.members[0].level, p.leadLevel);
  EXPECT_STREQ(state->party.members[0].nickname, "X");
}
TEST_F(PokemonLegacyImportTest, CapacityCheckedBeforeConversion) {
  expand(BOX_SIZE + 1);
  EXPECT_EQ(inspectLegacySave(data.data(), data.size(), p), LegacySaveStatus::Ready);
  ASSERT_TRUE(convert());
  EXPECT_EQ(state->box.count, BOX_SIZE);
  state->readingMinutes = 777;
  expand(BOX_SIZE + 2);
  EXPECT_EQ(inspectLegacySave(data.data(), data.size(), p), LegacySaveStatus::Incompatible);
  EXPECT_EQ(p.sequence, 1U);
  EXPECT_FALSE(peek());
  EXPECT_FALSE(convert());
  EXPECT_EQ(state->readingMinutes, 777U);
}
TEST_F(PokemonLegacyImportTest, StoneOverflowReportsIncompatible) {
  data[78] = 0;
  data[79] = 1;  // 256 in little-endian.
  seal();
  EXPECT_EQ(inspectLegacySave(data.data(), data.size(), p), LegacySaveStatus::Incompatible);
  EXPECT_EQ(p.sequence, 1U);
  EXPECT_FALSE(peek());
  EXPECT_FALSE(convert());
}
TEST_F(PokemonLegacyImportTest, InvalidRecordsAndHeaders) {
  const auto clean = data;
  for (int offset : {0, 4, 8, 12, 14, 16, 20, 24, 48, 108, 132, 140, 150, 151, 152, 186, 187}) {
    data = clean;
    data[offset] = 255;
    seal();
    EXPECT_FALSE(peek()) << offset;
    EXPECT_FALSE(convert()) << offset;
  }
  data = clean;
  data[128] ^= 1;
  EXPECT_FALSE(convert());
  data.pop_back();
  EXPECT_FALSE(peek());
}
}  // namespace
}  // namespace pokemon
