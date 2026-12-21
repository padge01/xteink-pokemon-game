add_library(pokemon_rules STATIC)
set_target_properties(pokemon_rules PROPERTIES CXX_STANDARD 17)
target_compile_definitions(pokemon_rules PRIVATE POKEMON_HOST_TEST)
target_include_directories(pokemon_rules PUBLIC ${REPO_ROOT}/lib/Pokemon PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_compile_options(pokemon_rules PRIVATE -Wall -Wextra -pedantic-errors -fno-exceptions)

function(pokemon_table generator csv header source)
  set(script "${REPO_ROOT}/scripts/generate_pokemon_${generator}.py")
  set(output "${CMAKE_CURRENT_BINARY_DIR}/Pokemon${header}.generated.h")
  add_custom_command(
    OUTPUT "${output}"
    COMMAND ${Python3_EXECUTABLE} "${script}" --output "${output}"
    DEPENDS "${script}" "${REPO_ROOT}/scripts/data/pokemon-${csv}.csv"
    VERBATIM
  )
  target_sources(pokemon_rules PRIVATE "${output}" "${REPO_ROOT}/lib/Pokemon/Pokemon${source}.cpp")
endfunction()

pokemon_table(v2_species kanto-v2 Species Species)
pokemon_table(stats stats Stats BaseStats)
pokemon_table(moves moves Moves MoveData)
pokemon_table(learnsets learnsets Learnsets Learnsets)
pokemon_table(items items Items ItemData)
pokemon_table(gyms gyms Gyms GymData)
pokemon_table(map kanto-map KantoMap KantoMap)
pokemon_table(trainers trainers Trainers Trainers)
pokemon_table(tms tms Tms Tms)
target_sources(pokemon_rules PRIVATE ${REPO_ROOT}/lib/Pokemon/PokemonTypeChart.cpp)

add_executable(PokemonDataTest PokemonDataTest.cpp)
target_link_libraries(PokemonDataTest PRIVATE pokemon_rules crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PokemonDataTest)
add_test(NAME PokemonGeneratorsTest COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/PokemonGeneratorsTest.py)
