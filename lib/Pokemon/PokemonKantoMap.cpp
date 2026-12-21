#if defined(CROSSINK_ENABLE_POKEMON) || defined(POKEMON_HOST_TEST)

#include "PokemonKantoMap.h"

#include <algorithm>

#include "PokemonKantoMap.generated.h"
#include "PokemonSpecies.h"

namespace pokemon {
namespace {
constexpr uint8_t AREA_COUNT = generated::AREA_COUNT;
static_assert(AREA_COUNT == MAP_CERULEAN_CAVE + 1);
static_assert(generated::AREAS[MAP_CERULEAN_CITY].gymIndex == 2);
static_assert(generated::AREAS[MAP_VERMILION_CITY].gymIndex == 3);
static_assert(generated::AREAS[MAP_SAFFRON_CITY].gymIndex == 6);
static_assert(generated::AREAS[MAP_INDIGO_PLATEAU].gymIndex == MAP_LEAGUE_GYM_INDEX);
static_assert(sizeof(generated::MAP_ART_BITS) == 2880);

bool isGymTown(const MapAreaData& area) { return area.gymIndex != 0 && area.gymIndex <= GYM_TOWN_COUNT; }

uint16_t bankCapFor(uint8_t frontier) {
  return frontier < MAP_INDIGO_PLATEAU && isGymTown(generated::AREAS[frontier])
             ? generated::AREAS[frontier + 1].stepsToNext / 2
             : 0;
}

// Indigo borrows Victory Road. Never borrow the Fly-only cave's pool.
uint8_t poolAreaFor(uint8_t areaId) {
  if (!generated::AREAS[areaId].isTown) return areaId;
  return areaId == MAP_INDIGO_PLATEAU ? areaId - 1 : areaId + 1;
}

uint16_t legendaryFor(uint8_t areaId, uint16_t battleProgress) {
  switch (areaId) {
    case MAP_SEAFOAM_ISLANDS:
      return 144;
    case MAP_ROCK_TUNNEL:
      // Power Plant next to Rock Tunnel requires Surf (Badge 5, Fuchsia).
      return battleProgress >= 5 ? 145 : 0;
    case MAP_VICTORY_ROAD:
      return 146;
    case MAP_CERULEAN_CAVE:
      return 150;
    default:
      return 0;
  }
}

bool drawBelow(const RandomSource& random, const uint32_t upperExclusive, uint32_t& output) {
  if (random.below == nullptr || upperExclusive == 0) return false;
  const uint32_t value = random.below(random.context, upperExclusive);
  if (value >= upperExclusive) return false;
  output = value;
  return true;
}

bool allFirst150Caught(const PokedexBits& caught) {
  for (uint16_t speciesId = 1; speciesId < KANTO_SPECIES_COUNT; ++speciesId) {
    if (!isSpeciesMarked(caught, speciesId)) return false;
  }
  return true;
}

bool hasUncaughtEvolution(uint16_t speciesId, const PokedexBits& caught, uint8_t depth = 0) {
  if (!isSpeciesMarked(caught, speciesId)) return true;
  if (depth >= 3) return false;
  for (const auto& rule : evolutionsFor(speciesId)) {
    if (hasUncaughtEvolution(rule.targetSpeciesId, caught, depth + 1)) return true;
  }
  return false;
}

uint32_t entryWeight(const MapWildEntry& entry, const PokedexBits& caught) {
  const uint32_t weight = entry.weight;
  return hasUncaughtEvolution(entry.speciesId, caught) ? weight * MAP_UNCAUGHT_WEIGHT_MULTIPLIER : weight;
}

}  // namespace

uint8_t kantoAreaCount() { return AREA_COUNT; }

const MapAreaData* kantoArea(const uint8_t areaId) {
  if (areaId >= AREA_COUNT) return nullptr;
  return &generated::AREAS[areaId];
}

TableView<MapWildEntry> kantoWildPool(const uint8_t areaId) {
  if (areaId >= AREA_COUNT) return {};
  const MapAreaData& area = generated::AREAS[areaId];
  return {generated::WILD_POOL + area.wildOffset, area.wildCount};
}

TableView<MapRoadSegment> kantoRoads() { return {generated::ROADS, generated::ROAD_COUNT}; }

MapArtView kantoMapArt() {
  return MapArtView{generated::MAP_ART_BITS, generated::MAP_ART_WIDTH, generated::MAP_ART_HEIGHT};
}

bool mapAreaUnlocked(const MapPosition& map, uint8_t areaId, uint16_t battleProgress) {
  if (areaId == MAP_CERULEAN_CAVE) return battleProgress >= CHAMPION_GYM_INDEX;
  return areaId <= MAP_INDIGO_PLATEAU && areaId <= map.highestUnlockedArea;
}

bool kantoMapValid(const MapPosition& map, uint16_t battleProgress) {
  if (map.highestUnlockedArea > MAP_INDIGO_PLATEAU || !mapAreaUnlocked(map, map.area, battleProgress)) return false;
  const auto& area = generated::AREAS[map.area];
  return (area.stepsToNext ? map.steps < area.stepsToNext : map.steps == 0) &&
         map.bankedSteps <= bankCapFor(map.highestUnlockedArea);
}

uint16_t kantoGymBankCap(uint8_t areaId) { return areaId < AREA_COUNT ? bankCapFor(areaId) : 0; }

MapStepResult advanceMapSteps(MapPosition& map, uint16_t minutes, uint16_t battleProgress) {
  MapStepResult result;
  result.currentArea = map.area;
  if (!kantoMapValid(map, battleProgress) || map.camping) return result;

  uint32_t remaining = minutes;
  while (map.area < MAP_INDIGO_PLATEAU) {
    const auto& area = generated::AREAS[map.area];
    if (isGymTown(area) && battleProgress < area.gymIndex) {
      result.blockedByGym = true;
      result.blockingGymIndex = area.gymIndex;
      if (map.area == map.highestUnlockedArea) {
        map.bankedSteps = std::min<uint32_t>(bankCapFor(map.area), map.bankedSteps + remaining);
      }
      break;
    }
    if (map.area == map.highestUnlockedArea) {
      remaining += map.bankedSteps;
      map.bankedSteps = 0;
    }
    if (remaining == 0) break;
    const uint16_t left = area.stepsToNext - map.steps;
    if (remaining < left) {
      map.steps += remaining;
      break;
    }
    remaining -= left;
    map.steps = 0;
    ++map.area;
    map.highestUnlockedArea = std::max(map.highestUnlockedArea, map.area);
    result.movedArea = true;
    if (generated::AREAS[map.area].isTown) result.arrivedInTown = true;
  }
  result.currentArea = map.area;
  return result;
}

MapStepResult applyBankedStepsAfterGymWin(MapPosition& map, uint16_t battleProgress) {
  return advanceMapSteps(map, 0, battleProgress);
}

bool toggleCamp(MapPosition& map) {
  map.camping = !map.camping;
  return map.camping;
}

bool flyToMapArea(MapPosition& map, uint8_t targetArea, uint16_t battleProgress, bool& arrivedInTown) {
  arrivedInTown = false;
  if (!kantoMapValid(map, battleProgress) || !mapAreaUnlocked(map, targetArea, battleProgress)) return false;
  if (targetArea != map.area) map.steps = 0;
  map.area = targetArea;
  map.camping = targetArea != map.highestUnlockedArea;
  arrivedInTown = generated::AREAS[targetArea].isTown;
  return true;
}

bool mapAllowsRoadTrainers(uint8_t areaId) { return areaId < AREA_COUNT && !generated::AREAS[areaId].isTown; }

bool rollAreaWildEncounter(uint8_t areaId, const PokedexBits& caughtSpecies, uint16_t battleProgress,
                           const RandomSource& random, uint16_t& speciesId, uint8_t& level) {
  if (areaId >= AREA_COUNT || random.below == nullptr) return false;
  if (areaId == MAP_CERULEAN_CAVE && battleProgress < CHAMPION_GYM_INDEX) return false;
  if (!isSpeciesMarked(caughtSpecies, 151) && allFirst150Caught(caughtSpecies)) {
    speciesId = 151;
    level = 70;
    return true;
  }

  const auto legendary = legendaryFor(areaId, battleProgress);
  uint32_t roll = 0;
  if (legendary != 0 && !isSpeciesMarked(caughtSpecies, legendary)) {
    if (!drawBelow(random, MAP_LEGENDARY_ODDS, roll)) return false;
    if (roll == 0) {
      speciesId = legendary;
      level = legendary == 150 ? 70 : 50;
      return true;
    }
  }

  const auto poolArea = poolAreaFor(areaId);
  const auto pool = kantoWildPool(poolArea);
  uint32_t total = 0;
  for (const auto& entry : pool) total += entryWeight(entry, caughtSpecies);
  if (!drawBelow(random, total, roll)) return false;
  for (const auto& entry : pool) {
    const uint32_t weight = entryWeight(entry, caughtSpecies);
    if (roll < weight) {
      const auto& area = generated::AREAS[poolArea];
      uint32_t levelRoll = 0;
      if (!drawBelow(random, area.maxLevel - area.minLevel + 1U, levelRoll)) return false;
      speciesId = entry.speciesId;
      level = static_cast<uint8_t>(area.minLevel + levelRoll);
      return true;
    }
    roll -= weight;
  }
  return false;
}
}  // namespace pokemon
#endif
