find_package(Python3 COMPONENTS Interpreter REQUIRED)

add_test(
  NAME PokemonArtPackTest
  COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${CMAKE_CURRENT_SOURCE_DIR}
)
