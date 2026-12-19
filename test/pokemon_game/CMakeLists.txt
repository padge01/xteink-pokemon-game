target_sources(pokemon_rules PRIVATE ${REPO_ROOT}/lib/Pokemon/PokemonGame.cpp)
add_executable(PokemonGameTest PokemonGameTest.cpp)
target_link_libraries(PokemonGameTest PRIVATE pokemon_rules crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PokemonGameTest)
