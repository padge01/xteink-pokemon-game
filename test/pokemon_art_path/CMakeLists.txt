add_executable(PokemonArtPathTest
  PokemonArtPathTest.cpp
  ${REPO_ROOT}/src/components/pokemon/PokemonArtPath.cpp
)

target_include_directories(PokemonArtPathTest PRIVATE ${REPO_ROOT}/src ${REPO_ROOT}/lib/Pokemon)
target_compile_definitions(PokemonArtPathTest PRIVATE CROSSINK_ENABLE_POKEMON=1)

target_link_libraries(PokemonArtPathTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(PokemonArtPathTest)
