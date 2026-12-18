add_executable(PokemonServiceTest PokemonServiceTest.cpp
  ${REPO_ROOT}/src/pokemon/PokemonService.cpp
  ${REPO_ROOT}/src/pokemon/PokemonHooks.cpp)
target_include_directories(PokemonServiceTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_link_libraries(PokemonServiceTest PRIVATE pokemon_store GTest::gtest_main)
target_compile_options(PokemonServiceTest PRIVATE -fno-exceptions)
gtest_discover_tests(PokemonServiceTest)
