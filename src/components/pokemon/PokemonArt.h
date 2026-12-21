#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)

#include <Bitmap.h>
#include <HalStorage.h>

#include <optional>

#include "components/themes/BaseTheme.h"

namespace pokemon {

// Keep the 256-byte palette off the render stack. One decoder serves all of
// the activity's files, without retaining a reference after each draw.
class PokemonArt {
  std::optional<Bitmap> bitmap;

  // Shared 2-bpp decoded and padded source scanlines, including the wide lab table.
  uint8_t decoded[128]{}, raw[64]{};
  bool read(const GfxRenderer* renderer, const char* path, Rect bounds, int scale, uint8_t* atlas,
            bool backSprite = false);

 public:
  bool drawScaled(const GfxRenderer& renderer, const char* path, Rect bounds, int scale = 1);
  bool drawTile(const GfxRenderer& renderer, const char* path, int tileIndex, int tileSize, int destX, int destY,
                int scale);
  bool tiles(const char* path, uint8_t* output, int columns, int rows);
  bool front(const GfxRenderer& renderer, uint16_t id, Rect bounds, int scale);
  bool thumbnail(const GfxRenderer& renderer, uint16_t id, Rect bounds);
  bool back(const GfxRenderer& renderer, uint16_t id, int left, int bottom);
  bool card(const GfxRenderer& renderer, uint16_t id, Rect bounds);

 private:
  static bool openPokedex(FsFile& file, uint16_t speciesId, bool landscape);
  bool draw(const GfxRenderer& renderer, FsFile& file, Rect bounds);
};
}  // namespace pokemon
#endif
