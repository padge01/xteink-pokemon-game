#include <HalStorage.h>
#include <Memory.h>
#include <PokemonGame.h>
#include <PokemonSaveBytes.h>
#include <PokemonStore.h>
#include <gtest/gtest.h>

#include <fstream>

namespace pokemon {
namespace {
constexpr auto A = "/.crosspoint/pokemon-save-a.bin";
constexpr auto B = "/.crosspoint/pokemon-save-b.bin";
struct PokemonStoreTest : testing::Test {
  PokemonStore store;
  uint32_t seed = 123;
  std::unique_ptr<PokemonState> s = makeUniqueNoThrow<PokemonState>();
  void SetUp() override {
    Storage = {};
    ASSERT_TRUE(s);
    ASSERT_TRUE(store.load(*s, seed));
    ASSERT_EQ(store.generation(), 0U);
  }
  void TearDown() override { EXPECT_FALSE(Storage.open); }
  bool write(uint32_t minutes) {
    s->bankedMinutes = minutes;
    return store.save(*s, ++seed);
  }
};
TEST_F(PokemonStoreTest, SleepCardRequiresExplicitOptInAndLeavesSaveAlone) {
  constexpr auto path = "/.crosspoint/pokemon-sleep";
  ASSERT_TRUE(write(5));
  const auto before = Storage.files.at(A);
  EXPECT_FALSE(PokemonStore::sleepCardEnabled());
  ASSERT_TRUE(PokemonStore::setSleepCardEnabled(true));
  EXPECT_TRUE(PokemonStore::sleepCardEnabled());
  EXPECT_EQ(Storage.files.at(path).size(), 1U);
  ASSERT_TRUE(PokemonStore::setSleepCardEnabled(false));
  EXPECT_FALSE(PokemonStore::sleepCardEnabled());
  Storage.files[path] = {1, 1};
  EXPECT_FALSE(PokemonStore::sleepCardEnabled());
  Storage.files[path] = {2};
  EXPECT_FALSE(PokemonStore::sleepCardEnabled());
  Storage.limit = 0;
  EXPECT_FALSE(PokemonStore::setSleepCardEnabled(true));
  EXPECT_FALSE(PokemonStore::sleepCardEnabled());
  EXPECT_EQ(Storage.files.at(A), before);
  EXPECT_EQ(store.generation(), 1U);
}
TEST_F(PokemonStoreTest, AlternatesAndRestoresHighestGeneration) {
  ASSERT_TRUE(write(5));
  auto first = Storage.files.at(A);
  ASSERT_TRUE(write(7));
  EXPECT_EQ(first, Storage.files.at(A));
  auto second = Storage.files.at(B);
  ASSERT_TRUE(write(9));
  EXPECT_EQ(second, Storage.files.at(B));
  EXPECT_NE(first, Storage.files.at(A));
  PokemonStore reopened;
  seed = 0;
  ASSERT_TRUE(reopened.load(*s, seed));
  EXPECT_EQ(reopened.generation(), 3U);
  EXPECT_EQ(seed, 126U);
  EXPECT_EQ(s->bankedMinutes, 9U);
}
TEST_F(PokemonStoreTest, InterruptedWriteAndCorruptReadbackPreserveActive) {
  ASSERT_TRUE(write(5));
  auto good = Storage.files.at(A);
  Storage.limit = 9;
  EXPECT_FALSE(write(6));
  EXPECT_EQ(store.generation(), 1U);
  EXPECT_EQ(Storage.files.at(A), good);
  ASSERT_TRUE(store.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 5U);
  Storage.limit = SIZE_MAX;
  Storage.corruptWrite = true;
  EXPECT_FALSE(write(7));
  EXPECT_EQ(Storage.files.at(A), good);
  ASSERT_TRUE(store.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 5U);
  Storage.corruptWrite = false;
  ASSERT_TRUE(write(8));
  EXPECT_EQ(store.generation(), 2U);
}
TEST_F(PokemonStoreTest, CorruptNewestWithValidChecksumFallsBack) {
  ASSERT_TRUE(write(5));
  ASSERT_TRUE(write(6));
  ASSERT_TRUE(write(7));
  auto& newest = Storage.files.at(A);
  newest[34] = 255;
  save::write32(newest.data() + 14,
                save::crc32(newest.data() + 18, newest.size() - 18, save::crc32(newest.data(), 14)));
  ASSERT_TRUE(store.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 6U);
  ASSERT_TRUE(write(9));
  EXPECT_EQ(store.generation(), 3U);
}
TEST_F(PokemonStoreTest, FutureVersionAllowsReadingOlderSaveButBlocksOverwrite) {
  ASSERT_TRUE(write(5));
  ASSERT_TRUE(write(6));
  Storage.files.at(B)[4] = 3;
  ASSERT_TRUE(store.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 5U);
  EXPECT_FALSE(write(7));
  EXPECT_EQ(Storage.writes, 2U);
}
TEST_F(PokemonStoreTest, OversizedFutureVersionInSlotBIsProtected) {
  ASSERT_TRUE(write(5));
  std::vector<uint8_t> future(MAX_SAVE_BYTES + 128, 0xAB);
  std::memcpy(future.data(), "PKSV", 4);
  future[4] = 3;
  future[5] = 0;
  Storage.files[B] = future;

  PokemonStore reopened;
  ASSERT_TRUE(reopened.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 5U);
  EXPECT_EQ(reopened.generation(), 1U);
  s->bankedMinutes = 6;
  EXPECT_FALSE(reopened.save(*s, ++seed));
  EXPECT_EQ(Storage.writes, 1U);
  EXPECT_EQ(Storage.files.at(B), future);
}
TEST_F(PokemonStoreTest, OversizedFutureVersionInBothSlotsRefusesLoadAndOverwrite) {
  std::vector<uint8_t> future(MAX_SAVE_BYTES + 64, 0xCD);
  std::memcpy(future.data(), "PKSV", 4);
  future[4] = 3;
  future[5] = 0;
  Storage.files[A] = future;
  Storage.files[B] = future;

  PokemonStore reopened;
  EXPECT_FALSE(reopened.load(*s, seed));
  EXPECT_FALSE(reopened.save(*s, ++seed));
  EXPECT_EQ(Storage.writes, 0U);
  EXPECT_EQ(Storage.files.at(A), future);
  EXPECT_EQ(Storage.files.at(B), future);
}
TEST_F(PokemonStoreTest, ThreeSaveSlotsAreIndependentAndSummarized) {
  EXPECT_EQ(PokemonStore::activeSlot(), 0U);
  EXPECT_FALSE(PokemonStore::setActiveSlot(3));
  ASSERT_TRUE(write(11));
  ASSERT_TRUE(PokemonStore::setActiveSlot(1));
  EXPECT_EQ(PokemonStore::activeSlot(), 1U);
  PokemonStore slot1;
  ASSERT_TRUE(slot1.load(*s, seed));
  EXPECT_EQ(slot1.generation(), 0U);
  RandomSource rng{nullptr, [](void*, uint32_t) { return 0U; }};
  ASSERT_TRUE(startNewGame(*s, 4, rng));
  s->battleProgress = 2;
  ASSERT_TRUE(slot1.save(*s, ++seed));
  EXPECT_TRUE(Storage.files.count("/.crosspoint/pokemon-save2-a.bin"));
  SaveSlotSummary summary;
  ASSERT_TRUE(PokemonStore::peekSlot(0, summary));
  EXPECT_FALSE(summary.occupied);  // Pre-starter bank is not an occupied adventure yet.
  ASSERT_TRUE(PokemonStore::peekSlot(1, summary));
  EXPECT_TRUE(summary.occupied);
  EXPECT_EQ(summary.leadSpeciesId, 4);
  EXPECT_EQ(summary.leadLevel, 5);
  EXPECT_EQ(summary.badges, 2);
  EXPECT_EQ(summary.caught, 1);
  ASSERT_TRUE(PokemonStore::peekSlot(2, summary));
  EXPECT_FALSE(summary.occupied);
  // Corrupt slot file defaults safely back to slot 0.
  Storage.files["/.crosspoint/pokemon-slot"] = {9};
  EXPECT_EQ(PokemonStore::activeSlot(), 0U);
}
TEST_F(PokemonStoreTest, LegacyInspectionReportsOlderIncompatibleAndReadErrorAndBindsSequence) {
  std::ifstream file(LEGACY_FIXTURE, std::ios::binary);
  std::vector<uint8_t> valid(std::istreambuf_iterator<char>(file), {});
  ASSERT_EQ(valid.size(), 192U);

  // Absent initially.
  LegacySavePreview p;
  EXPECT_EQ(store.inspectLegacySave(p), LegacySaveStatus::Absent);

  // Newer incompatible snapshot (>255 stones) with older importable snapshot.
  auto& a = Storage.files["/.crosspoint/pokemon-a.bin"];
  a = valid;
  auto& b = Storage.files["/.crosspoint/pokemon-b.bin"];
  b = valid;
  b[8] = b[132] = 5;
  b[78] = 300 & 0xFF;  // Stone count > 255.
  b[79] = (300 >> 8) & 0xFF;
  save::write32(b.data() + 188, save::crc32(b.data(), 188));
  EXPECT_EQ(store.inspectLegacySave(p), LegacySaveStatus::OlderSnapshotOnly);
  EXPECT_EQ(p.sequence, 1U);

  // Sequence binding rejects mismatched expected sequence.
  RandomSource rng{nullptr, [](void*, uint32_t upper) { return upper - 1; }};
  EXPECT_FALSE(store.importLegacySave(*s, rng, 999));
  EXPECT_TRUE(store.importLegacySave(*s, rng, 1U));

  // Only incompatible snapshots -> Incompatible.
  a = b;
  EXPECT_EQ(store.inspectLegacySave(p), LegacySaveStatus::Incompatible);
  EXPECT_EQ(p.sequence, 5U);

  // I/O failure -> ReadError (never disguised as Absent).
  Storage.failRead = true;
  EXPECT_EQ(store.inspectLegacySave(p), LegacySaveStatus::ReadError);
  Storage.failRead = false;
  EXPECT_EQ(Storage.writes, 0U);
}
TEST_F(PokemonStoreTest, FailedSyncAndReadCanRetry) {
  ASSERT_TRUE(write(5));
  Storage.failSync = true;
  EXPECT_FALSE(write(6));
  Storage.failSync = false;
  Storage.failRead = true;
  EXPECT_FALSE(write(7));
  EXPECT_EQ(Storage.writes, 2U);
  Storage.failRead = false;
  ASSERT_TRUE(write(8));
  ASSERT_TRUE(store.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 8U);
}
TEST_F(PokemonStoreTest, RefusesStaleWriter) {
  PokemonStore other;
  ASSERT_TRUE(other.load(*s, seed));
  ASSERT_TRUE(write(1));
  EXPECT_FALSE(other.save(*s, seed));
  EXPECT_EQ(Storage.writes, 1U);
}
TEST_F(PokemonStoreTest, ReadsHighestValidLegacySequenceWithoutWriting) {
  std::ifstream file(LEGACY_FIXTURE, std::ios::binary);
  auto& a = Storage.files["/.crosspoint/pokemon-a.bin"];
  a.assign(std::istreambuf_iterator<char>(file), {});
  ASSERT_EQ(a.size(), 192U);
  auto& b = Storage.files["/.crosspoint/pokemon-b.bin"];
  b = a;
  b[8] = b[132] = 3;
  save::write32(b.data() + 188, save::crc32(b.data(), 188));
  LegacySavePreview p;
  ASSERT_TRUE(store.peekLegacySave(p));
  EXPECT_EQ(p.sequence, 3U);
  b.pop_back();
  ASSERT_TRUE(store.peekLegacySave(p));
  EXPECT_EQ(p.sequence, 1U);
  EXPECT_EQ(Storage.writes, 0U);
}
}  // namespace
}  // namespace pokemon
