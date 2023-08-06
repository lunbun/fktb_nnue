project(pgn_parser)

add_executable(pgn_parser src/main.cc)

set_property(TARGET pgn_parser PROPERTY CXX_STANDARD 23)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(pgn_parser PRIVATE /Od /Zi /GR-)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(pgn_parser PRIVATE /Ox /DNDEBUG /GR-)
endif()

target_compile_definitions(pgn_parser PRIVATE
        PGN_PARSER_IGNORE_MATE_POSITIONS
        PGN_PARSER_IGNORE_DRAW_POSITIONS
        PGN_PARSER_FLIP_BLACK_TO_MOVE_POSITIONS)

target_include_directories(pgn_parser PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_subdirectory(src)
