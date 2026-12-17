#pragma once

#include <Bitmap.h>
#include <HalStorage.h>

#include <optional>

#include "components/themes/BaseTheme.h"

namespace pokemon {

// Keep the 256-byte palette off the render stack. One decoder serves all of
// the activity's files, without retaining a reference after each draw.
class PokemonArt {
  std::optional<Bitmap> bitmap;

 public:
  static bool openSpecies(FsFile& file, uint16_t speciesId, bool hero);
  static bool openPokedex(FsFile& file, uint16_t speciesId, bool landscape);
  bool draw(const GfxRenderer& renderer, FsFile& file, Rect bounds);
};
}  // namespace pokemon
