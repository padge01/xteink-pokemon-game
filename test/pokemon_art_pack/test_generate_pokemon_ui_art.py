"""Exercise optional pack generation with synthetic tiles and no network."""
import importlib.util
import tempfile
import unittest
from pathlib import Path

from PIL import Image

SCRIPT = Path(__file__).resolve().parents[2] / "scripts/generate_pokemon_ui_art.py"
SPEC = importlib.util.spec_from_file_location("generate_pokemon_ui_art", SCRIPT)
art = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(art)


class UiPackTest(unittest.TestCase):
    def test_integer_enlargement_precedes_ordered_dither(self):
        source = Image.new("RGBA", (2, 1), (255, 148, 58, 255))
        source.putpixel((1, 0), (0, 0, 0, 0))
        image = art.bayer(source, 2, ball=True)
        self.assertEqual(image.size, (4, 2))
        self.assertEqual([image.getpixel((x, y)) for y in range(2) for x in range(4)],
                         [0, 255, 255, 255, 255, 0, 255, 255])

    def test_yellow_species(self):
        species = art.yellow_species()
        self.assertEqual(set(species), set(range(1, 152)))
        self.assertEqual([species[n] for n in (1, 29, 32, 83, 122, 151)],
                         ["bulbasaur", "nidoranf", "nidoranm", "farfetchd", "mr.mime", "mew"])

    def test_local_tiles_front_back_and_item(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)
            output = source / "pokemon"
            for name in ("refs", "fronts", "backs", "items", "pokemon/heroes"):
                (source / name).mkdir(parents=True)
            hero = output / "heroes/004.bmp"
            hero.write_bytes(b"legacy")
            refs = source / "refs"
            (refs / "charmap.asm").write_text('charmap "A", $80\ncharmap "é", $81\n')
            (refs / "gymblocks").write_bytes(bytes(16))
            (refs / "map").write_bytes(bytes(15))
            for name in ("font.data", "font_extra.data", "gym"):
                Image.new("L", (128, 64), 0).save(refs / name, "PNG")
            for name in ("refs/prof.oak.data", "refs/api-ball", "fronts/004.png", "backs/004.png", "items/potion.png"):
                Image.new("L", (8, 8), 85).save(source / name, "PNG")

            art.generate(source, output)
            expected = {
                "ui/badges.bmp": (192, 24), "ui/font.bmp": (128, 56), "ui/frame.bmp": (48, 8),
                "ui/table.bmp": (480, 66), "ui/table-small.bmp": (432, 66),
                "ui/pokeball.bmp": (24, 24), "ui/oak.bmp": (48, 48),
                "ui/004-5.bmp": (40, 40), "backs/004.bmp": (48, 48), "items/potion.bmp": (32, 32)
            }
            for name, size in expected.items():
                with Image.open(output / name) as image:
                    self.assertEqual((image.mode, image.size), ("1", size))
            with Image.open(output / "ui/font.bmp") as image:
                self.assertEqual(image.getpixel((120, 40)), 0)  # é at glyph 95
                self.assertEqual(image.getpixel((24, 52)), 0)  # arrow at 99
            self.assertEqual(hero.read_bytes(), b"legacy")

            yellow = source / "yellow"
            (yellow / "front").mkdir(parents=True)
            (yellow / "back").mkdir()
            for number, slug in art.yellow_species().items():
                Image.new("L", (number % 7 + 2, 3), 85).save(yellow / "front" / f"{slug}.png")
                Image.new("L", (4, 5), 170).save(yellow / "back" / f"{slug}b.png")
            stone = output / "items/fire-stone.bmp"
            stone.write_bytes(b"legacy")
            Image.new("L", (4, 4), 85).save(source / "items/fire-stone.png")
            art.generate(source, output, yellow)
            self.assertEqual(hero.read_bytes(), b"legacy")
            self.assertEqual(stone.read_bytes(), b"legacy")
            self.assertEqual(len(list(output.rglob("*.bmp"))), 151 * 4 + 7 + 4)
            for number in range(1, 152):
                for factor in (3, 4, 5):
                    with Image.open(output / f"ui/{number:03}-{factor}.bmp") as image:
                        self.assertEqual(image.mode, "1")
                        self.assertEqual(image.size, ((number % 7 + 2) * factor, 3 * factor))
                with Image.open(output / f"backs/{number:03}.bmp") as image:
                    self.assertEqual((image.mode, image.size), ("1", (24, 30)))
                    self.assertEqual([image.getpixel((x, y)) for y in range(2) for x in range(2)], [0, 255, 255, 255])
