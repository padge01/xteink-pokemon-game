#!/usr/bin/env python3
"""Add optional 1-bit artwork to a local /pokemon tree. No network access.

--source accepts the design study directory (refs and v7/refs) or refs itself.
Additional sources are numbered fronts/NNN.png, backs/NNN.png and PokeAPI
items/<slug>.png. Never point --output at the only copy of an SD card.
"""
import argparse
import csv
import re
from pathlib import Path

from PIL import Image, ImageDraw, ImageOps


def paper(size):
    return Image.new("1", size, 255)


def scale(image, factor):
    return image.resize(tuple(n * factor for n in image.size), Image.Resampling.NEAREST)


def bayer(source, factor, ball=False):
    """Dither after integer enlargement so screen dots stay one pixel wide."""
    rgba = source.convert("RGBA")
    opaque = Image.new("RGBA", rgba.size, "white")
    opaque.alpha_composite(rgba)
    gray = scale(opaque.convert("L"), factor)
    output = paper(gray.size)
    for y in range(gray.height):
        for x in range(gray.width):
            value = gray.getpixel((x, y))
            ink = round((255 - value) * 4 / 255)
            if ball:
                # Keep the dark seam solid and the highlight paper-white.
                rgb = opaque.getpixel((x // factor, y // factor))[:3]
                if rgb == (255, 148, 58):
                    ink = 2
                elif rgb == (222, 90, 58):
                    ink = 3
                else:
                    ink = 4 if value < 150 else 0
            if ink > ((0, 2), (3, 1))[y % 2][x % 2]:
                output.putpixel((x, y), 0)
    return output


BADGE_GLYPHS = (
    # 0: Boulder Badge (faceted octagon)
    (
        ".......##########.......",
        "......#..........#......",
        ".....#..########..#.....",
        "....#..#::::::::#..#....",
        "...#..#::::::::::#..#...",
        "..#..#:::######:::#..#..",
        ".#..#:::#......#:::#..#.",
        "#..#:::#..####..#:::#..#",
        "#..#:::#..#..#..#:::#..#",
        "#..#:::#..#..#..#:::#..#",
        "#..#:::#..####..#:::#..#",
        "#..#:::#........#:::#..#",
        "#..#:::#........#:::#..#",
        "#..#:::#..####..#:::#..#",
        "#..#:::#..#..#..#:::#..#",
        "#..#:::#..#..#..#:::#..#",
        "#..#:::#..####..#:::#..#",
        ".#..#:::#......#:::#..#.",
        "..#..#:::######:::#..#..",
        "...#..#::::::::::#..#...",
        "....#..#::::::::#..#....",
        ".....#..########..#.....",
        "......#..........#......",
        ".......##########.......",
    ),
    # 1: Cascade Badge (teardrop)
    (
        "...........##...........",
        "..........#..#..........",
        ".........#::::#.........",
        "........#::::::#........",
        ".......#:::::::#........",
        "......#::..:::::#.......",
        ".....#::....:::::#......",
        "....#:::....::::::#.....",
        "...#::::...::::::::#....",
        "..#:::::..::::::::::#...",
        "..#::::::.::::::::::#...",
        ".#:::::::::::::::::::#..",
        ".#:::::#::::::::#::::#..",
        ".#::::::#::::::#:::::#..",
        ".#:::::::#::::#::::::#..",
        "..#:::::::#::#::::::#...",
        "..#:::::::::::::::::#...",
        "...#:::::::::::::::#....",
        "....#:::::::::::::#.....",
        ".....##:::::::::##......",
        ".......###::::###.......",
        "..........####..........",
        "........................",
        "........................",
    ),
    # 2: Thunder Badge (8-point sunburst)
    (
        "...........##...........",
        "..........#::#..........",
        "...##.....#::#.....##...",
        "...#:#...#::::#...#:#...",
        "....#:#.##::::##.#:#....",
        "....#::#::::::::#::#....",
        ".....#:::#.##.#:::#.....",
        "...###::::#..#::::###...",
        "..#::::::::..::::::::#..",
        ".#:::::::##..##:::::::#.",
        "##::::::#..##..#::::::##",
        "#::::::#..####..#::::::#",
        "#::::::#..####..#::::::#",
        "##::::::#..##..#::::::##",
        ".#:::::::##..##:::::::#.",
        "..#::::::::..::::::::#..",
        "...###::::#..#::::###...",
        ".....#:::#.##.#:::#.....",
        "....#::#::::::::#::#....",
        "....#:#.##::::##.#:#....",
        "...#:#...#::::#...#:#...",
        "...##.....#::#.....##...",
        "..........#::#..........",
        "...........##...........",
    ),
    # 3: Rainbow Badge (8-petal flower)
    (
        "..........####..........",
        ".........#::::#.........",
        "....####.#::::#.####....",
        "...#::::##::::##::::#...",
        "..#::::::##::##::::::#..",
        "..#:::::::#::#:::::::#..",
        "...#::::::####::::::#...",
        ".###:::::#....#:::::###.",
        "#:::::::#..##..#:::::::#",
        "#::::::#..#::#..#::::::#",
        "#::::::#.#::::#.#::::::#",
        ".######..#::::#..######.",
        ".######..#::::#..######.",
        "#::::::#.#::::#.#::::::#",
        "#::::::#..#::#..#::::::#",
        "#:::::::#..##..#:::::::#",
        ".###:::::#....#:::::###.",
        "...#::::::####::::::#...",
        "..#:::::::#::#:::::::#..",
        "..#::::::##::##::::::#..",
        "...#::::##::::##::::#...",
        "....####.#::::#.####....",
        ".........#::::#.........",
        "..........####..........",
    ),
    # 4: Soul Badge (iconic heart)
    (
        "........................",
        ".....####......####.....",
        "...##::::##..##::::##...",
        "..#::::::::##::::::::#..",
        ".#:::...::::#:::::::::#.",
        ".#::..::::::#:::::::::#.",
        "#:::..::::::#::::::::::#",
        "#:::::::::::#::::::::::#",
        "#:::::::::::#::::::::::#",
        "#:::::::::::#::::::::::#",
        ".#::::::::::#:::::::::#.",
        ".#::::::::::#:::::::::#.",
        "..#:::::::::#::::::::#..",
        "...#::::::::#:::::::#...",
        "....#:::::::#::::::#....",
        ".....#::::::#:::::#.....",
        "......#:::::#::::#......",
        ".......#::::#:::#.......",
        "........#:::#::#........",
        ".........#::#:#.........",
        "..........#::#..........",
        "...........##...........",
        "........................",
        "........................",
    ),
    # 5: Marsh Badge (concentric double circle)
    (
        "........########........",
        "......##::::::::##......",
        "....##::::::::::::##....",
        "...#::::::####::::::#...",
        "..#:::::##....##:::::#..",
        "..#::::#..####..#::::#..",
        ".#::::#..#::::#..#::::#.",
        ".#::::#.#::::::#.#::::#.",
        "#::::#..#::..::#..#::::#",
        "#::::#.#::.::.::#.#::::#",
        "#::::#.#::.::.::#.#::::#",
        "#::::#.#::::::::#.#::::#",
        "#::::#.#::::::::#.#::::#",
        "#::::#.#::::::::#.#::::#",
        "#::::#.#::::::::#.#::::#",
        "#::::#..#::::::#..#::::#",
        ".#::::#.#::::::#.#::::#.",
        ".#::::#..#::::#..#::::#.",
        "..#::::#..####..#::::#..",
        "..#:::::##....##:::::#..",
        "...#::::::####::::::#...",
        "....##::::::::::::##....",
        "......##::::::::##......",
        "........########........",
    ),
    # 6: Volcano Badge (flame emblem)
    (
        "...........##...........",
        "..........#::#..........",
        ".........#::::#.........",
        "........#::#:::#........",
        ".......#::#.#:::#.......",
        "......#::#...#:::#......",
        "......#:#.....#::#......",
        ".....#::#..#..#:::#.....",
        "....#::#..#:#..#:::#....",
        "...#::#..#:::#..#:::#...",
        "..#::#..#:::::#..#:::#..",
        "..#:#..#:::::::#..#::#..",
        ".#::#..#::::::::#..#::#.",
        ".#:#..#::::..::::#..#:#.",
        ".#:#..#:::....:::#..#:#.",
        ".#::#.#:::....:::#.#::#.",
        "..#::##::::..::::##::#..",
        "..#::::::::::::::::::#..",
        "...#::::::::::::::::#...",
        "....#::::::::::::::#....",
        ".....##::::::::::##.....",
        ".......###::::###.......",
        "..........####..........",
        "........................",
    ),
    # 7: Earth Badge (leafy feather)
    (
        ".................######.",
        "..............###::::::#",
        "............##:::::::::#",
        "..........##::::::::::#.",
        "........##:::::::::#::#.",
        ".......#:::::::::#:::#..",
        "......#::::::::#::::#...",
        ".....#::::::::#::::#....",
        "....#:::::::#:::::#.....",
        "....#::::::#:::::#......",
        "...#::::::#:::::#.......",
        "...#:::::#::::::#.......",
        "..#:::::#::::::#........",
        "..#::::#:::::::#........",
        "..#:::#:::::::#.........",
        "..#::#:::::::#..........",
        "..#:#:::::::#...........",
        "..##:::::::#............",
        "..#:::::::#.............",
        ".#:::::###..............",
        ".#::###.................",
        "#.##....................",
        "##......................",
        "#.......................",
    ),
)


def badges(ui):
    sheet = paper((24 * len(BADGE_GLYPHS), 24))
    for index, rows in enumerate(BADGE_GLYPHS):
        if len(rows) != 24 or any(len(row) != 24 for row in rows):
            raise ValueError(f"Badge {index} must be 24x24")
        ox = index * 24
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch == "#" or (ch == ":" and (x + y) % 2 == 0):
                    sheet.putpixel((ox + x, y), 0)
    sheet.save(ui / "badges.bmp")


def atlas(refs, ui):
    codes = {}
    for char, number in re.findall(r'charmap\s+"(.)",\s+\$([0-9a-fA-F]+)', (refs / "charmap.asm").read_text()):
        codes.setdefault(char, int(number, 16))
    main = Image.open(refs / "font.data").convert("1")
    extra = Image.open(refs / "font_extra.data").convert("1")

    def tile(char):
        if char == "→":
            image = paper((8, 8))
            draw = ImageDraw.Draw(image)
            draw.line((0, 4, 7, 4), 0)
            draw.line((4, 1, 7, 4, 4, 7), 0)
            return image
        code = codes.get(char, 0)
        if code < 96:
            return paper((8, 8))
        sheet, offset = (main, code - 128) if code >= 128 else (extra, code - 96)
        x, y = offset % 16 * 8, offset // 16 * 8
        return sheet.crop((x, y, x + 8, y + 8))

    # ASCII 32..126 followed by the five extended glyphs. One byte per tile row.
    font = paper((128, 56))
    for i, char in enumerate("".join(map(chr, range(32, 127))) + "é▶▼·→"):
        font.paste(tile(char), (i % 16 * 8, i // 16 * 8))
    font.save(ui / "font.bmp")
    frame = paper((48, 8))
    for i, char in enumerate("┌─┐└│┘"):
        frame.paste(tile(char), (i * 8, 0))
    frame.save(ui / "frame.bmp")


def table(refs, ui):
    sheet = Image.open(refs / "gym").convert("L")
    blocks = (refs / "gymblocks").read_bytes()
    room = (refs / "map").read_bytes()
    desk = Image.new("L", (64, 64), 255)
    for i, pos in enumerate((8, 9, 13, 14)):
        for j in range(16):
            tile = blocks[room[pos] * 16 + j]
            x, y = tile % 16 * 8, tile // 16 * 8
            desk.paste(sheet.crop((x, y, x + 8, y + 8)), (i % 2 * 32 + j % 4 * 8, i // 2 * 32 + j // 4 * 8))
    for width, name in ((160, "table"), (144, "table-small")):
        top = Image.new("L", (width, 22))
        for x in range(0, width, 16):
            sx = 0 if not x else 32 if x + 16 == width else 16
            top.paste(desk.crop((sx, 16, sx + 16, 38)), (x, 0))
        top = scale(top, 3)
        for y in range(top.height):
            for x in range(top.width):
                lum = top.getpixel((x, y))
                if lum == 170:
                    top.putpixel((x, y), 0 if (x + 4 * (y // 2)) % 8 == 0 and y % 2 == 0 else 255)
                elif lum == 85:
                    top.putpixel((x, y), 255 * ((x + y) % 2))
        top.convert("1", dither=Image.Dither.NONE).save(ui / (name + ".bmp"))


def yellow_species():
    csv_path = Path(__file__).parent / "data/pokemon-kanto-v2.csv"
    species = {}
    with csv_path.open(encoding="utf-8", newline="") as rows:
        for row in csv.DictReader(line for line in rows if not line.startswith("#")):
            slug = row["name"].lower().translate(str.maketrans("♀♂", "fm", " ’'"))
            number = int(row["id"])
            if number in species or slug in species.values():
                raise ValueError(f"Duplicate Yellow species: {number} {slug}")
            species[number] = slug
    if set(species) != set(range(1, 152)):
        raise ValueError("Expected Kanto species 1..151")
    return species


def generate(source, output, yellow_dir=None):
    refs = source / "refs" if (source / "refs").is_dir() else source
    ui = output / "ui"
    for directory in (ui, output / "backs", output / "items"):
        directory.mkdir(parents=True, exist_ok=True)
    atlas(refs, ui)
    badges(ui)
    table(refs, ui)
    bayer(Image.open(refs / "prof.oak.data"), 6).save(ui / "oak.bmp")
    ball = Image.open(refs / "api-ball").convert("RGBA")
    ball = ball.crop(ball.getbbox())
    bayer(ball, 3, True).save(ui / "pokeball.bmp")
    bayer(ball, 1, True).save(output / "items/poke-ball.bmp")
    for path in (source / "items").glob("*.png"):
        if path.stem.endswith("-stone") and (output / "items" / (path.stem + ".bmp")).exists():
            continue
        item = Image.open(path).convert("RGBA")
        item = item.crop(item.getbbox())
        item.thumbnail((32, 32), Image.Resampling.NEAREST)
        canvas = paper((32, 32))
        canvas.paste(bayer(item, 1), ((32 - item.width) // 2, (32 - item.height) // 2))
        canvas.save(output / "items" / (path.stem + ".bmp"))
    if yellow_dir is not None:
        for number, slug in yellow_species().items():
            sprite(output, "fronts", number, yellow_dir / "front" / f"{slug}.png")
            sprite(output, "backs", number, yellow_dir / "back" / f"{slug}b.png")
        return
    study = refs.parent / "v7/refs"
    for number, name in ((4, "charmander"), (6, "charizard"), (7, "squirtle"), (16, "pidgey"), (150, "mewtwo")):
        for folder, suffix in (("fronts", ""), ("backs", "b")):
            path = (refs if name == "charmander" and not suffix else study) / (name + suffix + ".data")
            if path.exists():
                sprite(output, folder, number, path)
    for folder in ("fronts", "backs"):
        for path in (source / folder).glob("*.png"):
            number = int(path.stem)
            if not 1 <= number <= 151:
                raise ValueError(path)
            sprite(output, folder, number, path)


def sprite(output, folder, number, path):
    image = Image.open(path).convert("RGBA")
    base = Image.new("RGBA", image.size, "white")
    base.alpha_composite(image)
    image = base.convert("L")
    image = image.crop(ImageOps.invert(image).getbbox())
    if folder == "backs":
        # Match the arena's 144-pixel square and preserve the original
        # outline. Dither at display resolution like the front variants.
        factor = max(1, min(6, 144 // max(image.size)))
        bayer(image, factor).save(output / "backs" / f"{number:03}.bmp")
    else:
        for factor in (3, 4, 5):
            bayer(image, factor).save(output / "ui" / f"{number:03}-{factor}.bmp")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--yellow-dir", type=Path, help="Use all front/ and back/ PNGs from pokeyellow/gfx/pokemon instead of study sprites")
    args = parser.parse_args()
    generate(args.source, args.output, args.yellow_dir)
