project(nn_lib)

add_library(nn_lib SHARED src/library.cc)

set_property(TARGET nn_lib PROPERTY CXX_STANDARD 23)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(nn_lib PRIVATE /Od /Zi /arch:AVX2)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(nn_lib PRIVATE /Ox /DNDEBUG /arch:AVX2)
endif()

target_include_directories(nn_lib PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_subdirectory(src)
