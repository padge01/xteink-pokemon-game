"""Exercise the actual PlatformIO hooks and CLI in isolated output directories."""

import runpy
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from types import MethodType

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "scripts"
TABLES = ("v2_species", "stats", "moves", "learnsets", "items", "gyms", "map", "trainers", "tms")


class Environment:
    def __init__(self, build, enabled):
        self.build = build
        self.enabled = enabled
        self.includes = set()

    def GetProjectOption(self, key, default):
        return ["-DCROSSINK_ENABLE_POKEMON=1"] if self.enabled and key == "build_flags" else default

    def subst(self, key):
        return str({"$PROJECT_DIR": ROOT, "$BUILD_DIR": self.build}[key])

    def AddMethod(self, function, name):
        setattr(self, name, MethodType(function, self))

    def AppendUnique(self, CPPPATH):
        self.includes.update(CPPPATH)

    def run(self, script):
        runpy.run_path(str(SCRIPTS / script), init_globals={"env": self, "Import": lambda name: None})


class PokemonGeneratorsTest(unittest.TestCase):
    def test_hooks_and_cli(self):
        with tempfile.TemporaryDirectory() as tmp:
            for enabled in (False, True):
                env = Environment(Path(tmp) / str(enabled), enabled)
                env.run("pokemon_tables.py")
                generated = env.build / "generated" / "pokemon"
                for table in TABLES:
                    with self.subTest(table=table, enabled=enabled):
                        before = set(generated.glob("*.generated.h"))
                        env.run(f"generate_pokemon_{table}_build.py")
                        if not enabled:
                            self.assertFalse(env.build.exists())
                            self.assertFalse(env.includes)
                            continue
                        header, = set(generated.glob("*.generated.h")) - before
                        self.assertEqual(env.includes, {str(generated)})
                        args = [sys.executable, str(SCRIPTS / f"generate_pokemon_{table}.py"), "--output"]
                        other = env.build / header.name
                        subprocess.run([*args, str(other)], check=True)
                        self.assertEqual(header.read_bytes(), other.read_bytes())
                        subprocess.run([*args, str(header), "--check"], check=True)
                        other.write_bytes(b"stale")
                        result = subprocess.run([*args, str(other), "--check"], capture_output=True)
                        self.assertNotEqual(result.returncode, 0)
                        self.assertEqual(other.read_bytes(), b"stale")


if __name__ == "__main__":
    unittest.main()
