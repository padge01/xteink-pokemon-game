#include <gtest/gtest.h>

#include "PokemonGame.h"
#include "PokemonTracker.h"
namespace {
using namespace pokemon;
TEST(PokemonTracker, InitialTwoMinWindowAndPageTurnsExtendToFiveMin) {
  PokemonTracker t;
  t.beginSession(0);
  // Opening a book grants a 2-minute initial window so page 1 counts without accidental sleep inflation.
  EXPECT_EQ(t.poll(600000), 2);
  EXPECT_EQ(t.pageTurn(660000), 0);
  EXPECT_EQ(t.poll(750000), 1);
  EXPECT_EQ(t.pageTurn(1600000), 4);
  EXPECT_EQ(t.poll(1660000), 1);
}
TEST(PokemonTracker, DebouncesRapidTurnsAndIgnoresStaleTimestamps) {
  PokemonTracker t;
  t.beginSession(100);
  t.pageTurn(100);
  t.pageTurn(1099);
  EXPECT_EQ(t.pageTurn(99), 0);
  EXPECT_EQ(t.poll(400000), 5);
  t.pageTurn(400000);
  EXPECT_EQ(t.poll(459999), 0);
  EXPECT_EQ(t.poll(460000), 1);
}
TEST(PokemonTracker, SleepExitIsIdempotentAndNoPreStarterBanking) {
  PokemonTracker t;
  PokemonState s;
  t.beginSession(0);
  t.pageTurn(0);
  EXPECT_TRUE(applyCreditedMinutes(s, t.endSession(120000), {}));
  EXPECT_TRUE(applyCreditedMinutes(s, t.endSession(240000), {}));
  EXPECT_EQ(s.bankedMinutes, 0u);
  EXPECT_EQ(t.pageTurn(300000), 0);
  EXPECT_EQ(t.poll(360000), 0);
  EXPECT_EQ(s.readingMinutes, 0u);
}
TEST(PokemonTracker, ClockWrapAndVerifiedFractionsAcrossBooks) {
  PokemonTracker t;
  t.beginSession(UINT32_MAX - 20000);
  t.pageTurn(UINT32_MAX - 19999);
  EXPECT_EQ(t.endSession(10000), 0);
  t.beginSession(600000);
  t.pageTurn(600000);
  EXPECT_EQ(t.endSession(630000), 1);
}
}  // namespace
