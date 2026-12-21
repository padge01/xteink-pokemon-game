#include <EpdFont.h>
#include <EpdFontFamily.h>
#include <PokemonSpecies.h>
#include <Utf8.h>
#include <builtinFonts/inter_10_bold.h>
#include <builtinFonts/inter_10_regular.h>
#include <builtinFonts/inter_12_bold.h>
#include <builtinFonts/inter_12_regular.h>
#include <builtinFonts/inter_8_regular.h>
#include <gtest/gtest.h>

#include <cstring>

namespace {

int countGenderPixels(const uint32_t cp, const int w, const int h) {
  int count = 0;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      if (syntheticGlyph::genderPixel(cp, x, y, w, h)) ++count;
    }
  }
  return count;
}

void assertAllSpeciesCovered(const EpdFontFamily& family, const EpdFontFamily::Style style) {
  for (uint16_t id = 1; id <= pokemon::KANTO_SPECIES_COUNT; ++id) {
    const pokemon::SpeciesData* species = pokemon::speciesData(id);
    ASSERT_NE(species, nullptr) << "missing species " << id;
    const auto* cursor = reinterpret_cast<const uint8_t*>(species->name);
    uint32_t cp = 0;
    while ((cp = utf8NextCodepoint(&cursor)) != 0) {
      const uint32_t fallback = family.getFallbackCodepoint(cp, style);
      EXPECT_NE(fallback, static_cast<uint32_t>(REPLACEMENT_GLYPH))
          << "species #" << id << " (" << species->name << ") codepoint U+" << std::hex << cp
          << " fell back to replacement glyph";
    }
  }
}

TEST(PokemonGlyphFallbackTest, AllKantoSpeciesRenderWithoutReplacementInBuiltinUiFonts) {
  const EpdFont ui8Regular(&inter_8_regular);
  const EpdFont ui10Regular(&inter_10_regular);
  const EpdFont ui10Bold(&inter_10_bold);
  const EpdFont ui12Regular(&inter_12_regular);
  const EpdFont ui12Bold(&inter_12_bold);

  const EpdFontFamily ui8Family(&ui8Regular);
  const EpdFontFamily ui10Family(&ui10Regular, &ui10Bold);
  const EpdFontFamily ui12Family(&ui12Regular, &ui12Bold);

  assertAllSpeciesCovered(ui8Family, EpdFontFamily::REGULAR);
  assertAllSpeciesCovered(ui10Family, EpdFontFamily::REGULAR);
  assertAllSpeciesCovered(ui10Family, EpdFontFamily::BOLD);
  assertAllSpeciesCovered(ui12Family, EpdFontFamily::REGULAR);
  assertAllSpeciesCovered(ui12Family, EpdFontFamily::BOLD);
}

TEST(PokemonGlyphFallbackTest, NidoranGenderSymbolsUseSyntheticFallbackAndMeasureWider) {
  const EpdFont ui10Regular(&inter_10_regular);
  const EpdFont ui10Bold(&inter_10_bold);
  const EpdFont ui12Regular(&inter_12_regular);
  const EpdFont ui12Bold(&inter_12_bold);

  const EpdFontFamily ui10Family(&ui10Regular, &ui10Bold);
  const EpdFontFamily ui12Family(&ui12Regular, &ui12Bold);

  const pokemon::SpeciesData* nidoranF = pokemon::speciesData(29);
  const pokemon::SpeciesData* nidoranM = pokemon::speciesData(32);
  ASSERT_NE(nidoranF, nullptr);
  ASSERT_NE(nidoranM, nullptr);
  EXPECT_STREQ(nidoranF->name, "Nidoran\xE2\x99\x80");
  EXPECT_STREQ(nidoranM->name, "Nidoran\xE2\x99\x82");

  for (const auto* family : {&ui10Family, &ui12Family}) {
    for (const auto style : {EpdFontFamily::REGULAR, EpdFontFamily::BOLD}) {
      EXPECT_EQ(family->getFallbackCodepoint(syntheticGlyph::FEMALE_SIGN, style), syntheticGlyph::FEMALE_SIGN);
      EXPECT_EQ(family->getFallbackCodepoint(syntheticGlyph::MALE_SIGN, style), syntheticGlyph::MALE_SIGN);

      int baseW = 0, baseH = 0;
      int femaleW = 0, femaleH = 0;
      int maleW = 0, maleH = 0;
      family->getTextDimensions("Nidoran", &baseW, &baseH, style);
      family->getTextDimensions(nidoranF->name, &femaleW, &femaleH, style);
      family->getTextDimensions(nidoranM->name, &maleW, &maleH, style);

      EXPECT_GT(femaleW, baseW);
      EXPECT_GT(maleW, baseW);
      EXPECT_GT(maleW, femaleW);
      EXPECT_GE(femaleH, baseH);
      EXPECT_GE(maleH, baseH);
    }
  }
}

TEST(PokemonGlyphFallbackTest, CurlyApostropheFallsBackToAsciiWhenMissing) {
  static const EpdGlyph asciiApostropheGlyphs[] = {
      {2, 5, fp4::fromPixel(4), 1, 12, 0, 0},
  };
  static const EpdUnicodeInterval asciiApostropheIntervals[] = {
      {'\'', '\'', 0},
  };
  static const EpdFontData minimalFontData = {
      nullptr,
      asciiApostropheGlyphs,
      asciiApostropheIntervals,
      1,
      16,
      12,
      -4,
      false,
      nullptr,
      0,
      nullptr,
      nullptr,
      nullptr,
      nullptr,
      0,
      0,
      0,
      0,
      nullptr,
      0,
      nullptr,
      nullptr,
      nullptr,
  };

  const EpdFont minimalFont(&minimalFontData);
  const EpdFontFamily minimalFamily(&minimalFont);

  EXPECT_EQ(minimalFamily.getFallbackCodepoint(syntheticGlyph::RIGHT_SINGLE_QUOTATION_MARK),
            static_cast<uint32_t>('\''));

  const EpdFont ui10Regular(&inter_10_regular);
  const EpdFontFamily ui10Family(&ui10Regular);
  EXPECT_EQ(ui10Family.getFallbackCodepoint(syntheticGlyph::RIGHT_SINGLE_QUOTATION_MARK),
            syntheticGlyph::RIGHT_SINGLE_QUOTATION_MARK);
}

TEST(PokemonGlyphFallbackTest, SyntheticGenderGlyphBitmapsAreValidAndDistinctAcrossUiSizes) {
  const EpdFontData* fonts[] = {&inter_8_regular, &inter_10_regular, &inter_10_bold, &inter_12_regular, &inter_12_bold};
  for (const EpdFontData* fontData : fonts) {
    const EpdFont font(fontData);
    const EpdGlyph* emGlyph = font.findGlyph('M');
    const int h = syntheticGlyph::genderHeight(fontData, emGlyph);
    const int wf = syntheticGlyph::genderWidth(syntheticGlyph::FEMALE_SIGN, h);
    const int wm = syntheticGlyph::genderWidth(syntheticGlyph::MALE_SIGN, h);

    ASSERT_GE(h, 12);
    ASSERT_GT(wf, 5);
    ASSERT_GT(wm, 5);

    const int femalePixels = countGenderPixels(syntheticGlyph::FEMALE_SIGN, wf, h);
    const int malePixels = countGenderPixels(syntheticGlyph::MALE_SIGN, wm, h);
    EXPECT_GT(femalePixels, wf * 2);
    EXPECT_GT(malePixels, wm * 2);

    // Female glyph is horizontally symmetric across its center axis.
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < wf; ++x) {
        EXPECT_EQ(syntheticGlyph::genderPixel(syntheticGlyph::FEMALE_SIGN, x, y, wf, h),
                  syntheticGlyph::genderPixel(syntheticGlyph::FEMALE_SIGN, wf - 1 - x, y, wf, h))
            << "asymmetry at (" << x << ", " << y << ") for size " << wf << "x" << h;
      }
    }

    // Male glyph draws its top-right arrowhead tip at (wm - 1, 0).
    EXPECT_TRUE(syntheticGlyph::genderPixel(syntheticGlyph::MALE_SIGN, wm - 1, 0, wm, h));
    EXPECT_FALSE(syntheticGlyph::genderPixel(syntheticGlyph::MALE_SIGN, 0, 0, wm, h));
  }
}

}  // namespace
