#!/usr/bin/env python3
"""Generate the Kanto walking map table from the hand-authored CSV."""

from __future__ import annotations

import argparse
import csv
import json
from dataclasses import dataclass
from pathlib import Path

HEADERS = (
    "id", "name", "is_town", "gym_index", "steps_to_next", "min_level", "max_level", "map_x", "map_y", "wild_species",
)
INDIGO_PLATEAU = 25
CERULEAN_CAVE = 26
MAIN_PATH_MINUTES = 3000
GYM_TOWN_COUNT = 8
LEAGUE_GYM_INDEX = 9  # Indigo Plateau
SPECIES_COUNT = 151
MAX_STEPS = 0xFFFF
MAX_POOL = 255  # wildCount is a uint8_t
MAX_WEIGHT = 255
MAP_ART_WIDTH = 160
MAP_ART_HEIGHT = 144
MAP_ART_STRIDE = MAP_ART_WIDTH // 8

# Canonical roads on the 20x18 Game Boy Town Map tile grid (tile coords * 5 in CSV).
# Kept minimal for runtime metadata; the full authentic road ribbons are baked into the 160x144 art.
CANONICAL_ROADS: tuple[tuple[int, int, int, int, int], ...] = (
    (0, 5, 255, 255, 5),    # Pallet -> Pewter
    (5, 8, 255, 255, 8),    # Pewter -> Cerulean
    (8, 10, 255, 255, 10),  # Cerulean -> Vermilion
    (8, 12, 80, 15, 12),    # Cerulean -> Rock Tunnel -> Lavender
    (12, 15, 255, 255, 15), # Lavender -> Saffron -> Celadon
    (15, 17, 30, 30, 17),   # Celadon -> Cycling Road -> Fuchsia
    (17, 21, 50, 80, 21),   # Fuchsia -> Seafoam -> Cinnabar
    (21, 0, 255, 255, 22),  # Cinnabar -> Route 21 -> Pallet
    (2, 25, 10, 45, 25),    # Viridian -> Victory Road -> Indigo Plateau
)


def _render_kanto_map_art(cave_tile: tuple[int, int]) -> bytes:
    """Rasterize a faithful 160x144 (20x18 tile) Game Boy-style Kanto Town Map in 1-bit ink.

    Uses 4 clean monochrome e-ink tones matching the original 4-shade Game Boy palette:
      - White (0% ink):   wide 8px Kanto land roads, town centers, top-left title notch
      - Light (12.5% dots): Kanto landmass / grass
      - Water (12.5% wave): classic Game Boy ocean wave tiles with diagonal coastal bevels
      - Solid (100% ink): notched double-rail border + corner rivets, city squares,
                          dungeon rings (o), sea-route stepping dots, coastlines
    """
    w, h = MAP_ART_WIDTH, MAP_ART_HEIGHT
    # Build exact 160x144 terrain mask using crisp 45-degree-snapped water polygons
    # matching the classic Game Boy Town Map coastline with zero diagonal tile seams.
    def in_poly(x: float, y: float, poly: tuple[tuple[int, int], ...]) -> bool:
        inside = False
        j = len(poly) - 1
        for i in range(len(poly)):
            xi, yi = poly[i]
            xj, yj = poly[j]
            if ((yi > y) != (yj > y)) and (x < (xj - xi) * (y - yi) / (yj - yi) + xi):
                inside = not inside
            j = i
        return inside

    # Two ocean polygons inside the playable map interior (x in 8..152, y in 8..136):
    ne_bay = ((120, 8), (152, 8), (152, 32), (144, 32))
    # Join the bays under Route 21, leaving Cinnabar as a separate island.
    southern_sea = (
        (8, 96), (16, 88), (24, 96), (24, 112), (32, 120), (40, 112),
        (40, 104), (48, 96), (56, 96), (64, 88), (64, 80), (56, 80),
        (64, 72), (72, 80), (80, 80), (88, 88), (88, 96), (96, 104),
        (88, 104), (80, 104), (72, 112), (64, 112), (72, 120), (80, 128),
        (88, 128), (96, 120), (120, 120), (128, 112), (128, 104), (136, 104),
        (136, 96), (144, 88), (144, 80), (136, 88), (136, 48), (152, 32),
        (152, 136), (8, 136),
    )
    cinnabar_land = ((24, 128), (32, 120), (40, 120), (48, 128), (48, 136), (24, 136))
    water_polys = (ne_bay, southern_sea)

    # Cell codes: 0=notch(white), 1=land, 2=water, 3=road(white)
    kind = [[1] * w for _ in range(h)]
    for y in range(h):
        cy = y + 0.5
        row = kind[y]
        for x in range(w):
            if x < 10 * 8 and y < 2 * 8:
                row[x] = 0
                continue
            cx = x + 0.5
            if any(in_poly(cx, cy, p) for p in water_polys) and not in_poly(cx, cy, cinnabar_land):
                row[x] = 2
            else:
                row[x] = 1

    # Wide 8px white Kanto road tiles (from the 20x18 classic Town Map).
    road_tiles: set[tuple[int, int]] = set()
    def add_road_rect(x0: int, y0: int, x1: int, y1: int) -> None:
        for ty in range(y0, y1 + 1):
            for tx in range(x0, x1 + 1):
                road_tiles.add((tx, ty))

    # Cerulean Cape (Route 24/25)
    add_road_rect(12, 1, 14, 1)
    add_road_rect(12, 2, 12, 3)
    # Indigo Plateau -> Victory Road -> Route 22 -> Viridian
    add_road_rect(2, 3, 2, 9)
    add_road_rect(3, 9, 4, 9)
    # Pewter -> Viridian -> Pallet -> Route 21 top -> Cinnabar
    add_road_rect(4, 4, 4, 13)
    add_road_rect(4, 15, 4, 16)
    add_road_rect(5, 16, 5, 16)
    # Pewter -> Route 3 -> Mt. Moon -> Route 4 -> Cerulean
    add_road_rect(5, 4, 7, 4)
    add_road_rect(7, 3, 12, 3)
    # Cerulean -> Route 9/10 -> Rock Tunnel -> Lavender
    add_road_rect(13, 3, 16, 3)
    add_road_rect(16, 4, 16, 6)
    # Cerulean -> Route 5 -> Saffron -> Route 6 -> Vermilion -> Route 11
    add_road_rect(12, 4, 12, 10)
    add_road_rect(13, 10, 16, 10)
    # Celadon -> Route 7 -> Saffron -> Route 8 -> Lavender
    add_road_rect(9, 6, 16, 6)
    # Celadon -> Route 16/17 (Cycling Road)
    add_road_rect(6, 6, 8, 6)
    add_road_rect(6, 7, 6, 11)
    # Lavender -> Route 12/13/14/15 -> Fuchsia -> Route 18 -> Cycling Road south
    add_road_rect(16, 7, 16, 12)
    add_road_rect(13, 12, 15, 12)
    add_road_rect(13, 13, 13, 14)
    add_road_rect(8, 14, 12, 14)
    # Fuchsia -> Route 19 top
    add_road_rect(10, 15, 10, 15)
    # Seafoam Islands tile (white tile in the southern sea)
    road_tiles.add((7, 16))

    # Overlay roads onto land/sea (roads are pure white 8x8 tiles).
    for tx, ty in road_tiles:
        for dy in range(8):
            row = kind[ty * 8 + dy]
            for dx in range(8):
                row[tx * 8 + dx] = 3

    ink = [[False] * w for _ in range(h)]

    def put(x: int, y: int, val: bool = True) -> None:
        if 0 <= x < w and 0 <= y < h:
            ink[y][x] = val

    # 8x8 airy Game Boy horizontal ocean ripple tile (12.5% ink — lighter & calmer than dense
    # checker so sea-route stepping dots and coastlines pop cleanly on 1-bit e-ink!).
    wave_tile = (
        ".##.....",
        "#..#....",
        "........",
        "........",
        ".....##.",
        "....#..#",
        "........",
        "........",
    )

    # 1. Fill land (crisp 12.5% fine dot stipple) and water (calm horizontal Game Boy waves).
    for y in range(h):
        krow = kind[y]
        wrow = wave_tile[y & 7]
        for x in range(w):
            k = krow[x]
            if k == 1:
                # Calm fine dot grid for land (1 in 8 pixels) so white roads stand out cleanly.
                if (y & 1) == 0 and ((x + y) & 3) == 0:
                    put(x, y, True)
            elif k == 2:
                if wrow[x & 7] == "#":
                    put(x, y, True)

    # 2. Crisp 1px coastline where land touches water.
    for y in range(h):
        for x in range(w):
            if kind[y][x] != 1:
                continue
            for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < h and 0 <= nx < w and kind[ny][nx] == 2:
                    put(x, y, True)
                    break

    # 3. Classic sea-route stepping dots (Route 21, Cycling Road south water, Route 19/20)
    #    with a clean 1px white halo around each 2x2 buoy so they read effortlessly over waves.
    def draw_sea_dot(cx: int, cy: int) -> None:
        for dy in (-1, 0, 1, 2):
            for dx in (-1, 0, 1, 2):
                put(cx + dx, cy + dy, False)
        put(cx, cy, True)
        put(cx + 1, cy, True)
        put(cx, cy + 1, True)
        put(cx + 1, cy + 1, True)

    # Route 21 (Pallet -> Cinnabar)
    for sy in (113, 117):
        draw_sea_dot(35, sy)
    # Cycling Road water bridge -> Route 18
    for sy in (98, 102, 106, 110, 115):
        draw_sea_dot(51, sy)
    for sx in (56, 60):
        draw_sea_dot(sx, 115)
    # Route 20 (Cinnabar -> Seafoam -> Route 19 -> Fuchsia)
    for sx in (49, 53, 65, 69, 73, 77, 83):
        draw_sea_dot(sx, 131)

    # 4. Crisp round 6x6 Game Boy dungeon rings (o) centered in their 8x8 road tiles:
    #    Victory Road (2,5), Viridian Forest (4,5), Mt. Moon (8,3), Rock Tunnel (16,4), Seafoam (7,16)
    ring_pat = (
        "........",
        "...##...",
        "..#..#..",
        ".#....#.",
        ".#....#.",
        "..#..#..",
        "...##...",
        "........",
    )
    for tx, ty in ((2, 5), (4, 5), (8, 3), (16, 4), (7, 16), cave_tile):
        ox, oy = tx * 8, ty * 8
        for dy in range(8):
            for dx in range(8):
                put(ox + dx, oy + dy, ring_pat[dy][dx] == "#")

    # 5. Classic Game Boy 8x8 City / Town squares:
    city_pat = (
        "########",
        "#......#",
        "#.####.#",
        "#.#..#.#",
        "#.#..#.#",
        "#.####.#",
        "#......#",
        "########",
    )
    for tx, ty in ((2, 3), (4, 4), (4, 9), (4, 12), (4, 16), (9, 6), (10, 14), (12, 3), (12, 6), (12, 10), (16, 6)):
        ox, oy = tx * 8, ty * 8
        for dy in range(8):
            for dx in range(8):
                put(ox + dx, oy + dy, city_pat[dy][dx] == "#")

    # 6. Clear the outer 2px margin outside the notched Game Boy frame so the rails sit cleanly.
    for y in range(h):
        for x in range(w):
            if y < 2 or y >= h - 2 or x < 2 or x >= w - 2:
                put(x, y, False)
            elif x < 10 * 8 + 2 and y < 2 * 8 + 2:
                put(x, y, False)

    # Iconic Game Boy notched double-rail border with circular corner rivets!
    def draw_h_rail(y_tile: int, tx0: int, tx1: int) -> None:
        oy = y_tile * 8
        for x in range(tx0 * 8, (tx1 + 1) * 8):
            put(x, oy + 1, False)
            put(x, oy + 2, True)
            put(x, oy + 3, False)
            put(x, oy + 4, False)
            put(x, oy + 5, True)
            put(x, oy + 6, False)

    def draw_v_rail(x_tile: int, ty0: int, ty1: int) -> None:
        ox = x_tile * 8
        for y in range(ty0 * 8, (ty1 + 1) * 8):
            put(ox + 1, y, False)
            put(ox + 2, y, True)
            put(ox + 3, y, False)
            put(ox + 4, y, False)
            put(ox + 5, y, True)
            put(ox + 6, y, False)

    draw_h_rail(2, 0, 10)   # under notch
    draw_v_rail(10, 0, 2)   # right side of notch
    draw_h_rail(0, 10, 19)  # top rail right of notch
    draw_v_rail(19, 0, 17)  # right rail
    draw_h_rail(17, 0, 19)  # bottom rail
    draw_v_rail(0, 2, 17)   # left rail below notch

    rivet_pat = (
        "..####..",
        ".#....#.",
        "#......#",
        "#..##..#",
        "#..##..#",
        "#......#",
        ".#....#.",
        "..####..",
    )
    for tx, ty in ((0, 2), (10, 2), (10, 0), (19, 0), (19, 17), (0, 17)):
        ox, oy = tx * 8, ty * 8
        for dy in range(8):
            for dx in range(8):
                put(ox + dx, oy + dy, rivet_pat[dy][dx] == "#")

    # Pack MSB-first into 2,880 bytes.
    packed = bytearray(MAP_ART_STRIDE * h)
    for y in range(h):
        row = ink[y]
        base = y * MAP_ART_STRIDE
        for x in range(w):
            if row[x]:
                packed[base + (x >> 3)] |= 0x80 >> (x & 7)
    return bytes(packed)


class DataError(RuntimeError):
    pass


@dataclass(frozen=True)
class WildEntry:
    species_id: int
    weight: int


@dataclass(frozen=True)
class Area:
    area_id: int
    name: str
    is_town: bool
    gym_index: int
    steps_to_next: int
    min_level: int
    max_level: int
    map_x: int
    map_y: int
    wild: tuple[WildEntry, ...]


def _int(row: dict[str, str], key: str, area: str) -> int:
    try:
        return int(row[key])
    except (TypeError, ValueError) as error:
        raise DataError(f"area {area}: {key} must be a number") from error


def parse_wild(value: str, area_id: int) -> tuple[WildEntry, ...]:
    entries: list[WildEntry] = []
    for encoded in filter(None, value.split(";")):
        fields = encoded.split(":")
        if len(fields) != 2:
            raise DataError(f"area {area_id}: invalid wild entry {encoded!r} (want species:weight)")
        try:
            species_id, weight = int(fields[0]), int(fields[1])
        except ValueError as error:
            raise DataError(f"area {area_id}: non-numeric wild entry {encoded!r}") from error
        if not 1 <= species_id <= SPECIES_COUNT or not 1 <= weight <= MAX_WEIGHT:
            raise DataError(f"area {area_id}: wild entry {encoded!r} out of range")
        if species_id in (144, 145, 146, 150, 151):
            raise DataError("special encounters cannot appear in ordinary pools")
        if any(entry.species_id == species_id for entry in entries):
            raise DataError(f"area {area_id}: species {species_id} listed twice")
        entries.append(WildEntry(species_id, weight))
    if len(entries) > MAX_POOL:
        raise DataError(f"area {area_id}: more than {MAX_POOL} wild entries")
    return tuple(entries)


def load_map(path: Path) -> list[Area]:
    with path.open("r", encoding="utf-8", newline="") as source:
        comment = source.readline()
        if not comment.startswith("#"):
            raise DataError("map CSV must start with a '#' comment line")
        reader = csv.DictReader(source)
        if tuple(reader.fieldnames or ()) != HEADERS:
            raise DataError("map CSV headers do not match the schema")
        areas: list[Area] = []
        for row in reader:
            label = row.get("id") or "?"
            area_id = _int(row, "id", label)
            if area_id != len(areas):
                raise DataError("area ids must be continuous from 0")
            name = row["name"]
            if not name:
                raise DataError(f"area {area_id}: name is empty")
            is_town_value = _int(row, "is_town", label)
            if is_town_value not in (0, 1):
                raise DataError(f"area {area_id}: is_town must be 0 or 1")
            is_town = is_town_value == 1
            gym_index = _int(row, "gym_index", label)
            steps = _int(row, "steps_to_next", label)
            min_level, max_level = _int(row, "min_level", label), _int(row, "max_level", label)
            map_x, map_y = _int(row, "map_x", label), _int(row, "map_y", label)
            wild = parse_wild(row["wild_species"], area_id)
            if not 0 <= gym_index <= LEAGUE_GYM_INDEX:
                raise DataError(f"area {area_id}: gym_index out of range")
            if gym_index != 0 and not is_town:
                raise DataError(f"area {area_id}: only towns hold a gym")
            if map_x % 5 or map_y % 5 or not (0 <= map_x <= 95 and 0 <= map_y <= 85):
                raise DataError(f"area {area_id}: map coordinates must encode a 20x18 tile multiplied by 5")
            if is_town:
                if steps != 0 or wild or min_level != 0 or max_level != 0:
                    raise DataError(f"area {area_id}: a town has no steps, levels or wild pool")
            else:
                if area_id == CERULEAN_CAVE:
                    if steps != 0:
                        raise DataError("Cerulean Cave is a Fly-only destination")
                elif not 1 <= steps <= MAX_STEPS:
                    raise DataError(f"area {area_id}: a route needs 1-{MAX_STEPS} steps")
                if not 1 <= min_level <= max_level <= 100:
                    raise DataError(f"area {area_id}: invalid level range")
                if not wild:
                    raise DataError(f"area {area_id}: a route needs a wild pool")
            areas.append(Area(area_id, name, is_town, gym_index, steps, min_level, max_level, map_x, map_y, wild))
    if len(areas) != CERULEAN_CAVE + 1 or areas[CERULEAN_CAVE].is_town:
        raise DataError("the map must end with Cerulean Cave at area 26")
    if sum(area.steps_to_next for area in areas[:INDIGO_PLATEAU]) != MAIN_PATH_MINUTES:
        raise DataError("main path must take 3,000 minutes")
    if not areas[0].is_town or areas[0].gym_index != 0:
        raise DataError("the first area must be a town without a gym")
    if areas[INDIGO_PLATEAU].gym_index != LEAGUE_GYM_INDEX:
        raise DataError("area 25 must be the Indigo Plateau (gym_index 9)")
    gyms = [area.gym_index for area in areas if area.gym_index != 0]
    if gyms != list(range(1, LEAGUE_GYM_INDEX + 1)):
        raise DataError("gym towns must appear once each, in order 1-9")
    for previous, current in zip(areas, areas[1:]):
        if previous.is_town and current.is_town:
            raise DataError(f"areas {previous.area_id} and {current.area_id}: two towns need a route between them")
    if sum(len(area.wild) for area in areas) > MAX_STEPS:
        raise DataError("wild pool too large for a uint16_t offset")
    return areas


def _c_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=False)


def generate(areas: list[Area]) -> str:
    lines = [
        "// Generated by scripts/generate_pokemon_map.py. Do not edit.",
        "#pragma once",
        "",
        "namespace pokemon::generated {",
        "",
    ]
    for area in areas:
        lines.append(f"static constexpr char MAP_AREA_NAME_{area.area_id:02d}[] = {_c_string(area.name)};")
    lines.extend(("", "static constexpr MapWildEntry WILD_POOL[] = {"))
    for area in areas:
        for entry in area.wild:
            lines.append(f"    MapWildEntry{{{entry.species_id}, {entry.weight}}},")
    lines.extend(("};", "", "static constexpr MapAreaData AREAS[] = {"))
    offset = 0
    for area in areas:
        lines.append(
            "    MapAreaData{"
            f"{area.area_id}, MAP_AREA_NAME_{area.area_id:02d}, {'true' if area.is_town else 'false'}, "
            f"{area.gym_index}, {area.steps_to_next}, {area.min_level}, {area.max_level}, "
            f"{area.map_x}, {area.map_y}, {offset}, {len(area.wild)}"
            "},"
        )
        offset += len(area.wild)
    lines.extend(
        (
            "};",
            "",
            f"static constexpr uint8_t AREA_COUNT = {len(areas)};",
            "static_assert(sizeof(AREAS) / sizeof(AREAS[0]) == AREA_COUNT);",
            "",
            "static constexpr MapRoadSegment ROADS[] = {",
        )
    )
    roads = [r for r in CANONICAL_ROADS if r[0] < len(areas) and r[1] < len(areas)]
    for from_id, to_id, elbow_x, elbow_y, unlock_area in roads:
        lines.append(f"    MapRoadSegment{{{from_id}, {to_id}, {elbow_x}, {elbow_y}, {unlock_area}}},")
    cave = areas[CERULEAN_CAVE]
    art = _render_kanto_map_art((cave.map_x // 5, cave.map_y // 5))
    lines.extend(
        (
            "};",
            f"static constexpr uint8_t ROAD_COUNT = {len(roads)};",
            "",
            f"static constexpr uint16_t MAP_ART_WIDTH = {MAP_ART_WIDTH};",
            f"static constexpr uint16_t MAP_ART_HEIGHT = {MAP_ART_HEIGHT};",
            "static constexpr uint8_t MAP_ART_BITS[] = {",
        )
    )
    for row_start in range(0, len(art), 16):
        chunk = ", ".join(f"0x{b:02x}" for b in art[row_start : row_start + 16])
        lines.append(f"    {chunk},")
    lines.extend(
        (
            "};",
            "",
            "}  // namespace pokemon::generated",
            "",
        )
    )
    return "\n".join(lines)


def main() -> int:
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path, default=root / "scripts/data/pokemon-kanto-map.csv")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    rendered = generate(load_map(args.input))
    if args.check:
        if not args.output.exists() or args.output.read_text(encoding="utf-8") != rendered:
            raise DataError(f"generated map table is stale: {args.output}")
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(rendered, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
