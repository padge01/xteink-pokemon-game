target_sources(pokemon_rules PRIVATE ${REPO_ROOT}/lib/Pokemon/PokemonBattle.cpp)
add_executable(PokemonBattleTest PokemonBattleTest.cpp)
target_link_libraries(PokemonBattleTest PRIVATE pokemon_rules crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PokemonBattleTest)
