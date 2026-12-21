#pragma once

#include <cstdint>

#include "PokemonTypes.h"

namespace pokemon {

// One main-path area or the post-game cave, generated from
// scripts/data/pokemon-kanto-map.csv into flash.
struct MapAreaData {
  uint8_t areaId;
  const char* name;
  bool isTown;
  uint8_t gymIndex;      // 0: none; 1-8: the gym in this town; 9: the Indigo Plateau
  uint16_t stepsToNext;  // reading minutes from this area into the next; 0 for towns
  uint8_t minLevel;      // wild level range; 0 for towns
  uint8_t maxLevel;
  uint8_t mapX;  // Zero-based tile coordinates multiplied by 5, y grows south
  uint8_t mapY;
  uint16_t wildOffset;  // into the flat wild pool
  uint8_t wildCount;
};

struct MapWildEntry {
  uint16_t speciesId;
  uint8_t weight;
};

// One orthogonal road segment on the Kanto Town Map. elbowX/elbowY == 255 means straight line.
struct MapRoadSegment {
  uint8_t fromArea;
  uint8_t toArea;
  uint8_t elbowX;
  uint8_t elbowY;
  uint8_t unlockArea;
};

// Flash-resident 1-bit Kanto Town Map coastline and terrain bitmap (MSB-first, 1 = black ink).
struct MapArtView {
  const uint8_t* bits = nullptr;
  uint16_t width = 0;
  uint16_t height = 0;
};

constexpr uint8_t MAP_CERULEAN_CITY = 8;
constexpr uint8_t MAP_VERMILION_CITY = 10;
constexpr uint8_t MAP_ROCK_TUNNEL = 11;
constexpr uint8_t MAP_SAFFRON_CITY = 19;
constexpr uint8_t MAP_SEAFOAM_ISLANDS = 20;
constexpr uint8_t MAP_VICTORY_ROAD = 24;
constexpr uint8_t MAP_INDIGO_PLATEAU = 25;
constexpr uint8_t MAP_CERULEAN_CAVE = 26;
constexpr uint8_t MAP_LEAGUE_GYM_INDEX = 9;
constexpr uint8_t MAP_UNCAUGHT_WEIGHT_MULTIPLIER = 3;
constexpr uint32_t MAP_LEGENDARY_ODDS = 10;

struct MapPosition {
  uint8_t area = 0;
  uint8_t highestUnlockedArea = 0;  // Main path only. The cave is unlocked by progress.
  uint16_t steps = 0;
  uint16_t bankedSteps = 0;
  bool camping = false;
};

struct MapStepResult {
  bool movedArea = false;
  bool arrivedInTown = false;  // At least one town crossed, even when walking continues.
  bool blockedByGym = false;
  uint8_t blockingGymIndex = 0;
  uint8_t currentArea = 0;
};

uint8_t kantoAreaCount();
const MapAreaData* kantoArea(uint8_t areaId);
TableView<MapWildEntry> kantoWildPool(uint8_t areaId);
TableView<MapRoadSegment> kantoRoads();
MapArtView kantoMapArt();
bool kantoMapValid(const MapPosition& map, uint16_t battleProgress);
uint16_t kantoGymBankCap(uint8_t areaId);
bool mapAreaUnlocked(const MapPosition& map, uint8_t areaId, uint16_t battleProgress);

// One step per reading minute. Arrive on the exact final minute of a route.
// A closed gym banks up to one following route. Camping pauses movement only.
MapStepResult advanceMapSteps(MapPosition& map, uint16_t minutes, uint16_t battleProgress);
MapStepResult applyBankedStepsAfterGymWin(MapPosition& map, uint16_t battleProgress);
bool toggleCamp(MapPosition& map);
// Flying back camps at the destination. Fly to the furthest main area to resume.
bool flyToMapArea(MapPosition& map, uint8_t targetArea, uint16_t battleProgress, bool& arrivedInTown);
bool mapAllowsRoadTrainers(uint8_t areaId);

// The caller controls encounter timing and the random stream, including while camping.
// Invalid area, locked cave or invalid draws leave both output values unchanged.
bool rollAreaWildEncounter(uint8_t areaId, const PokedexBits& caughtSpecies, uint16_t battleProgress,
                           const RandomSource& random, uint16_t& speciesId, uint8_t& level);
}  // namespace pokemon
