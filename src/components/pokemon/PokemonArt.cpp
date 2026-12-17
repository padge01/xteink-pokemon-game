#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonArt.h"

#include <GfxRenderer.h>
#include <Logging.h>

#include <algorithm>

#include "PokemonArtPath.h"

namespace pokemon {
namespace {
bool openPath(FsFile& file, const char* path) {
  if (path && Storage.openFileForRead("PKART", path, file)) return true;
  LOG_ERR("PKART", "Cannot open %s", path ? path : "invalid art path");
  return false;
}
}  // namespace

bool PokemonArt::openSpecies(FsFile& file, uint16_t speciesId, bool hero) {
  char path[64];
  return openPath(file, pokemonSpeciesArtPath(speciesId, hero, path, sizeof(path)));
}

bool PokemonArt::openPokedex(FsFile& file, uint16_t speciesId, bool landscape) {
  char path[64];
  return openPath(file, pokemonPokedexArtPath(speciesId, landscape, path, sizeof(path)));
}

bool PokemonArt::draw(const GfxRenderer& renderer, FsFile& file, Rect bounds) {
  if (!file || bounds.width <= 0 || bounds.height <= 0) return false;
  bitmap.emplace(file);
  const auto result = bitmap->parseHeaders();
  if (result != BmpReaderError::Ok || !bitmap->is1Bit()) {
    LOG_ERR("PKART", "Expected 1-bit BMP, got %u bpp (%s)", bitmap->getBpp(), Bitmap::errorToString(result));
    bitmap.reset();
    return false;
  }

  // drawBitmap only shrinks and anchors at the top left. Center the fitted image.
  const int w = bitmap->getWidth();
  const int h = bitmap->getHeight();
  const int width = std::min({w, bounds.width, w * bounds.height / h});
  const int height = std::min({h, bounds.height, h * bounds.width / w});
  const bool rendered = renderer.drawBitmap(*bitmap, bounds.x + (bounds.width - width) / 2,
                                            bounds.y + (bounds.height - height) / 2, bounds.width, bounds.height);
  bitmap.reset();
  if (!rendered) LOG_ERR("PKART", "Could not draw %dx%d BMP", w, h);
  return rendered;
}
}  // namespace pokemon
#endif
