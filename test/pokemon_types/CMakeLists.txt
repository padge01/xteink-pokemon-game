find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(POKEMON_SPECIES_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(POKEMON_SPECIES_GENERATED_HEADER
    "${POKEMON_SPECIES_GENERATED_DIR}/PokemonSpecies.generated.h")

add_custom_command(
  OUTPUT "${POKEMON_SPECIES_GENERATED_HEADER}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${POKEMON_SPECIES_GENERATED_DIR}"
  COMMAND ${Python3_EXECUTABLE}
          "${REPO_ROOT}/scripts/generate_pokemon_v2_species.py"
          --input "${REPO_ROOT}/scripts/data/pokemon-kanto-v2.csv"
          --output "${POKEMON_SPECIES_GENERATED_HEADER}"
  DEPENDS
    "${REPO_ROOT}/scripts/generate_pokemon_v2_species.py"
    "${REPO_ROOT}/scripts/data/pokemon-kanto-v2.csv"
  VERBATIM
)

add_executable(PokemonTypesTest
  PokemonTypesTest.cpp
  "${POKEMON_SPECIES_GENERATED_HEADER}"
  ${REPO_ROOT}/lib/Pokemon/PokemonTypes.cpp
  ${REPO_ROOT}/lib/Pokemon/PokemonSpecies.cpp
)

target_include_directories(PokemonTypesTest PRIVATE
  "${POKEMON_SPECIES_GENERATED_DIR}"
)

target_link_libraries(PokemonTypesTest PRIVATE
  crosspoint_test_common
)

add_test(NAME PokemonTypesTest COMMAND PokemonTypesTest)

add_executable(PokemonGlyphFallbackTest
  PokemonGlyphFallbackTest.cpp
  "${POKEMON_SPECIES_GENERATED_HEADER}"
  ${REPO_ROOT}/lib/Pokemon/PokemonSpecies.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFont.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFontFamily.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
)

target_include_directories(PokemonGlyphFallbackTest PRIVATE
  "${POKEMON_SPECIES_GENERATED_DIR}"
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/lib/Utf8
)

target_link_libraries(PokemonGlyphFallbackTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(PokemonGlyphFallbackTest)

add_test(
  NAME PokemonSpeciesGeneratorTest
  COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/PokemonSpeciesGeneratorTest.py"
          "${REPO_ROOT}/scripts/generate_pokemon_v2_species.py"
          "${REPO_ROOT}/scripts/data/pokemon-kanto-v2.csv"
          "${REPO_ROOT}/scripts/generate_pokemon_v2_species_build.py"
          "${REPO_ROOT}/platformio.ini"
)
