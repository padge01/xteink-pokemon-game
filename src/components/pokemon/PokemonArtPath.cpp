#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonArtPath.h"

#include <cstdio>

namespace pokemon {
namespace {

const char* finishPath(char* output, const size_t outputSize, const int written) {
  if (written < 0 || static_cast<size_t>(written) >= outputSize) {
    if (output != nullptr && outputSize != 0) output[0] = '\0';
    return nullptr;
  }
  return output;
}

const char* itemSlug(const EvolutionItem item) {
  switch (item) {
    case EvolutionItem::MoonStone:
      return "moon-stone";
    case EvolutionItem::FireStone:
      return "fire-stone";
    case EvolutionItem::ThunderStone:
      return "thunder-stone";
    case EvolutionItem::WaterStone:
      return "water-stone";
    case EvolutionItem::LeafStone:
      return "leaf-stone";
    case EvolutionItem::None:
    case EvolutionItem::LinkCable:
      return nullptr;
  }
  return nullptr;
}

const char* bagItemSlug(const uint8_t itemId) {
  switch (itemId) {
    case 1:
      return "moon-stone";
    case 2:
      return "fire-stone";
    case 3:
      return "thunder-stone";
    case 4:
      return "water-stone";
    case 5:
      return "leaf-stone";
    case 6:
      return "link-cable";
    case 7:
      return "poke-ball";
    case 8:
      return "great-ball";
    case 9:
      return "ultra-ball";
    case 10:
      return "master-ball";
    case 11:
      return "potion";
    case 12:
      return "super-potion";
    case 13:
      return "hyper-potion";
    case 15:
      return "revive";
    case 17:
      return "full-restore";
    case 23:
      return "full-heal";
    default:
      return nullptr;
  }
}

}  // namespace

const char* pokemonUiArtPath(UiArt asset) {
  static constexpr const char* paths[] = {
      "/pokemon/ui/font.bmp",  "/pokemon/ui/frame.bmp",       "/pokemon/ui/oak.bmp",    "/pokemon/ui/pokeball.bmp",
      "/pokemon/ui/table.bmp", "/pokemon/ui/table-small.bmp", "/pokemon/ui/badges.bmp", "/pokemon/trainers/red.bmp"};
  const auto index = static_cast<size_t>(asset);
  return index < sizeof(paths) / sizeof(*paths) ? paths[index] : nullptr;
}

const char* pokemonGymArtPath(uint8_t gymIndex, char* output, size_t size) {
  if (!output || !size) return nullptr;
  output[0] = 0;
  if (!gymIndex || gymIndex > 13) return nullptr;
  return finishPath(output, size, std::snprintf(output, size, "/pokemon/trainers/gym-%02u.bmp", unsigned(gymIndex)));
}

const char* pokemonTrainerArtPath(uint8_t trainerClassIndex, char* output, size_t size) {
  if (!output || !size) return nullptr;
  output[0] = 0;
  if (trainerClassIndex > 17) return nullptr;
  return finishPath(output, size,
                    std::snprintf(output, size, "/pokemon/trainers/class-%02u.bmp", unsigned(trainerClassIndex)));
}

const char* pokemonBackArtPath(uint16_t id, char* output, size_t size) {
  if (!output || !size) return nullptr;
  output[0] = 0;
  if (!id || id > KANTO_SPECIES_COUNT) return nullptr;
  return finishPath(output, size, std::snprintf(output, size, "/pokemon/backs/%03u.bmp", unsigned(id)));
}

const char* pokemonFrontArtPath(uint16_t id, int scale, char* output, size_t size) {
  if (!output || !size) return nullptr;
  output[0] = 0;
  if (!id || id > KANTO_SPECIES_COUNT || scale < 3 || scale > 5) return nullptr;
  return finishPath(output, size, std::snprintf(output, size, "/pokemon/ui/%03u-%d.bmp", unsigned(id), scale));
}

const char* pokemonSpeciesArtPath(const uint16_t speciesId, const bool hero, char* output, const size_t outputSize) {
  if (output == nullptr || outputSize == 0) return nullptr;
  output[0] = '\0';
  if (speciesId == 0 || speciesId > KANTO_SPECIES_COUNT) return nullptr;
  return finishPath(output, outputSize,
                    std::snprintf(output, outputSize, hero ? "/pokemon/heroes/%03u.bmp" : "/pokemon/sprites/%03u.bmp",
                                  static_cast<unsigned>(speciesId)));
}

const char* pokemonPokedexArtPath(const uint16_t speciesId, const bool landscape, char* output,
                                  const size_t outputSize) {
  if (output == nullptr || outputSize == 0) return nullptr;
  output[0] = '\0';
  if (speciesId == 0 || speciesId > KANTO_SPECIES_COUNT) return nullptr;
  return finishPath(output, outputSize,
                    std::snprintf(output, outputSize, "/pokemon/pokedex/%s/%03u.bmp",
                                  landscape ? "landscape" : "portrait", static_cast<unsigned>(speciesId)));
}

const char* pokemonItemArtPath(const EvolutionItem item, const bool hero, char* output, const size_t outputSize) {
  if (output == nullptr || outputSize == 0) return nullptr;
  output[0] = '\0';
  const char* slug = itemSlug(item);
  if (slug == nullptr) return nullptr;
  return finishPath(
      output, outputSize,
      std::snprintf(output, outputSize, hero ? "/pokemon/heroes/items/%s.bmp" : "/pokemon/items/%s.bmp", slug));
}

const char* pokemonBagItemArtPath(const uint8_t itemId, char* output, const size_t outputSize) {
  if (output == nullptr || outputSize == 0) return nullptr;
  output[0] = '\0';
  const char* slug = bagItemSlug(itemId);
  if (slug == nullptr) return nullptr;
  return finishPath(output, outputSize, std::snprintf(output, outputSize, "/pokemon/heroes/items/%s.bmp", slug));
}

}  // namespace pokemon

#endif
