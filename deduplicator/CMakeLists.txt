project(deduplicator)

add_executable(deduplicator src/main.cc)

set_property(TARGET deduplicator PROPERTY CXX_STANDARD 23)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(deduplicator PRIVATE /Od /Zi /arch:AVX2)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(deduplicator PRIVATE /Ox /DNDEBUG /arch:AVX2)
endif()

target_include_directories(deduplicator PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_subdirectory(src)
