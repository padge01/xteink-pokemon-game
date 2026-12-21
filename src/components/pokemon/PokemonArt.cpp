#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonArt.h"

#include <GfxRenderer.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "PokemonArtPath.h"

namespace pokemon {
namespace {
bool openPath(FsFile& file, const char* path) {
  if (path && Storage.openFileForRead("PKART", path, file)) return true;
  LOG_ERR("PKART", "Cannot open %s", path ? path : "invalid art path");
  return false;
}
}  // namespace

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

bool PokemonArt::drawScaled(const GfxRenderer& renderer, const char* path, Rect bounds, int scale) {
  return read(&renderer, path, bounds, scale, nullptr);
}

bool PokemonArt::drawTile(const GfxRenderer& renderer, const char* path, int tileIndex, int tileSize, int destX,
                          int destY, int scale) {
  if (!path || tileIndex < 0 || tileSize <= 0 || scale < 1 || !Storage.exists(path)) return false;
  FsFile file;
  if (!openPath(file, path)) return false;
  bitmap.emplace(file);
  const auto stream = [&]() {
    if (bitmap->parseHeaders() != BmpReaderError::Ok || !bitmap->is1Bit()) return false;
    const int w = bitmap->getWidth(), h = bitmap->getHeight();
    const int x0 = tileIndex * tileSize;
    if (h != tileSize || x0 + tileSize > w || bitmap->getRowBytes() > static_cast<int>(sizeof(raw)) ||
        (w + 3) / 4 > static_cast<int>(sizeof(decoded)))
      return false;
    for (int row = 0; row < h; ++row) {
      if (bitmap->readNextRow(decoded, raw) != BmpReaderError::Ok) return false;
      const int y = bitmap->isTopDown() ? row : h - 1 - row;
      int start = -1;
      for (int dx = 0; dx < tileSize; ++dx) {
        const int x = x0 + dx;
        const bool ink = !(decoded[x / 4] & (0x80 >> (2 * (x % 4))));
        if (ink && start < 0) start = dx;
        if (start >= 0 && (!ink || dx == tileSize - 1)) {
          renderer.fillRect(destX + start * scale, destY + y * scale, (dx - start + ink) * scale, scale);
          start = -1;
        }
      }
    }
    return true;
  };
  const bool ok = stream();
  bitmap.reset();
  file.close();
  if (!ok) LOG_ERR("PKART", "Invalid tile in %s", path);
  return ok;
}

bool PokemonArt::tiles(const char* path, uint8_t* output, int columns, int rows) {
  if (!output || columns <= 0 || rows <= 0) return false;
  memset(output, 0, columns * rows * 8);
  return read(nullptr, path, Rect{0, 0, columns * 8, rows * 8}, 1, output);
}

bool PokemonArt::read(const GfxRenderer* renderer, const char* path, Rect bounds, int scale, uint8_t* atlas,
                      bool backSprite) {
  if (!path || scale < 1 || !Storage.exists(path)) return false;
  FsFile file;
  if (!openPath(file, path)) return false;
  bitmap.emplace(file);
  bool oversized = false;
  const auto stream = [&]() {
    if (bitmap->parseHeaders() != BmpReaderError::Ok || !bitmap->is1Bit()) return false;
    const int w = bitmap->getWidth(), h = bitmap->getHeight();
    if (w <= 0 || h <= 0) return false;
    // Original pack backs are native tiles. Newer packs enlarge before
    // dithering so the dots stay one display pixel wide.
    if (backSprite) scale = std::max(1, std::min({6, bounds.width / w, bounds.height / h}));
    oversized = w > bounds.width / scale || h > bounds.height / scale;
    if (oversized || bitmap->getRowBytes() > static_cast<int>(sizeof(raw))) return false;
    if (atlas && (w != bounds.width || h != bounds.height)) return false;
    const int left = bounds.x + (backSprite ? 0 : (bounds.width - w * scale) / 2);
    const int top = bounds.y + (bounds.height - h * scale) / (backSprite ? 1 : 2);
    for (int row = 0; row < h; ++row) {
      if (bitmap->readNextRow(decoded, raw) != BmpReaderError::Ok) return false;
      const int y = bitmap->isTopDown() ? row : h - 1 - row;
      int start = -1;
      for (int x = 0; x < w; ++x) {
        const bool ink = !(decoded[x / 4] & (0x80 >> (2 * (x % 4))));
        if (atlas) {
          if (ink) atlas[y * (w / 8) + x / 8] |= 128 >> (x % 8);
        } else {
          if (ink && start < 0) start = x;
          if (start >= 0 && (!ink || x == w - 1)) {
            renderer->fillRect(left + start * scale, top + y * scale, (x - start + ink) * scale, scale);
            start = -1;
          }
        }
      }
    }
    return true;
  };
  const bool ok = stream();
  bitmap.reset();
  file.close();
  if (!ok && !oversized) LOG_ERR("PKART", "Invalid %s", path);
  return ok;
}

bool PokemonArt::front(const GfxRenderer& renderer, uint16_t id, Rect bounds, int scale) {
  char path[48];
  // Large species can exceed the arena or import preview at the preferred scale.
  for (; scale >= 3; --scale) {
    if (drawScaled(renderer, pokemonFrontArtPath(id, scale, path, sizeof(path)), bounds)) return true;
  }
  // All original heroes have a 120 by 90 canvas.
  return drawScaled(renderer, pokemonSpeciesArtPath(id, true, path, sizeof(path)), bounds,
                    std::min(bounds.width / 120, bounds.height / 90));
}

bool PokemonArt::thumbnail(const GfxRenderer& renderer, uint16_t id, Rect bounds) {
  char path[48];
  // Decimate the 3x Yellow front sprite cleanly (every 3rd pixel) so native 56x56 art stays crisp
  // inside a ~60px Home strip without OR-darkening ordered dither dots.
  if (Storage.exists(pokemonFrontArtPath(id, 3, path, sizeof(path)))) {
    FsFile file;
    if (openPath(file, path)) {
      bitmap.emplace(file);
      const auto stream = [&]() {
        if (bitmap->parseHeaders() != BmpReaderError::Ok || !bitmap->is1Bit()) return false;
        const int w = bitmap->getWidth(), h = bitmap->getHeight();
        if (w <= 0 || h <= 0 || bitmap->getRowBytes() > static_cast<int>(sizeof(raw)) ||
            (w + 3) / 4 > static_cast<int>(sizeof(decoded)))
          return false;
        const int step =
            std::max(1, std::max((w + bounds.width - 1) / bounds.width, (h + bounds.height - 1) / bounds.height));
        const int outW = (w + step - 1) / step;
        const int outH = (h + step - 1) / step;
        const int left = bounds.x + (bounds.width - outW) / 2;
        const int top = bounds.y + (bounds.height - outH) / 2;
        for (int row = 0; row < h; ++row) {
          if (bitmap->readNextRow(decoded, raw) != BmpReaderError::Ok) return false;
          const int y = bitmap->isTopDown() ? row : h - 1 - row;
          if (y % step != step / 2) continue;
          const int dy = top + y / step;
          for (int x = step / 2; x < w; x += step) {
            if (!(decoded[x / 4] & (0x80 >> (2 * (x % 4))))) renderer.fillRect(left + x / step, dy, 1, 1);
          }
        }
        return true;
      };
      const bool ok = stream();
      bitmap.reset();
      file.close();
      if (ok) return true;
    }
  }
  return drawScaled(renderer, pokemonSpeciesArtPath(id, false, path, sizeof(path)), bounds, 1);
}

bool PokemonArt::back(const GfxRenderer& renderer, uint16_t id, int left, int bottom) {
  char path[48];
  if (read(&renderer, pokemonBackArtPath(id, path, sizeof(path)), Rect{left, bottom - 144, 144, 144}, 1, nullptr, true))
    return true;
  return front(renderer, id, Rect{left, bottom - 180, 180, 180}, 3);
}

bool PokemonArt::card(const GfxRenderer& renderer, uint16_t id, Rect bounds) {
  FsFile file;
  if (!openPokedex(file, id, bounds.width > bounds.height)) return false;
  const bool ok = draw(renderer, file, bounds);
  file.close();
  return ok;
}
}  // namespace pokemon
#endif
