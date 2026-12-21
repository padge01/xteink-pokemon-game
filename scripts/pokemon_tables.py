"""Register private, per-environment table generation for Pokémon builds."""

from pathlib import Path
import runpy

Import("env")


def generate_table(env, table, header):
    if "-DCROSSINK_ENABLE_POKEMON=1" not in env.GetProjectOption("build_flags", []):
        return
    scripts = Path(env.subst("$PROJECT_DIR")) / "scripts"
    output = Path(env.subst("$BUILD_DIR")) / "generated" / "pokemon" / header
    generator = runpy.run_path(str(scripts / f"generate_pokemon_{table}.py"))
    source = {"v2_species": "kanto-v2", "map": "kanto-map"}.get(table, table)
    loader = generator["load_species" if table == "v2_species" else f"load_{table}"]
    rendered = generator["generate"](loader(scripts / "data" / f"pokemon-{source}.csv"))
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != rendered:
        output.write_text(rendered, encoding="utf-8", newline="\n")
    env.AppendUnique(CPPPATH=[str(output.parent)])


env.AddMethod(generate_table, "GeneratePokemonTable")
