add_library(pokemon_store STATIC ${REPO_ROOT}/src/pokemon/PokemonStore.cpp)
target_include_directories(pokemon_store PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src/pokemon ${REPO_ROOT}/lib/Memory)
target_compile_definitions(pokemon_store PUBLIC CROSSINK_ENABLE_POKEMON=1
  LEGACY_FIXTURE="${REPO_ROOT}/test/pokemon_legacy_import/fixtures/pokemon-a.bin")
target_link_libraries(pokemon_store PUBLIC pokemon_rules crosspoint_test_common)
target_compile_options(pokemon_store PRIVATE -fno-exceptions)
add_executable(PokemonStoreTest PokemonStoreTest.cpp)
target_link_libraries(PokemonStoreTest PRIVATE pokemon_store GTest::gtest_main)
gtest_discover_tests(PokemonStoreTest)
