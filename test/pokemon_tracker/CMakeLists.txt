target_sources(pokemon_rules PRIVATE ${REPO_ROOT}/lib/Pokemon/PokemonTracker.cpp)
add_executable(PokemonTrackerTest PokemonTrackerTest.cpp)
target_link_libraries(PokemonTrackerTest PRIVATE pokemon_rules crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PokemonTrackerTest)
