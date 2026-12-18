#include <HalStorage.h>
#include <Memory.h>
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
  Storage.files.at(B)[4] = 2;
  ASSERT_TRUE(store.load(*s, seed));
  EXPECT_EQ(s->bankedMinutes, 5U);
  EXPECT_FALSE(write(7));
  EXPECT_EQ(Storage.writes, 2U);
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
