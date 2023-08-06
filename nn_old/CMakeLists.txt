project(chess_nn)

add_executable(chess_nn src/main.cc)

set_property(TARGET chess_nn PROPERTY CXX_STANDARD 23)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(chess_nn PRIVATE /Od /Zi /arch:AVX2)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(chess_nn PRIVATE /Ox /DNDEBUG /arch:AVX2)
endif()

target_include_directories(chess_nn PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")

find_package(Torch REQUIRED)

target_link_libraries(chess_nn PRIVATE
        "${TORCH_LIBRARIES}")

# The following code block is suggested to be used on Windows.
# According to https://github.com/pytorch/pytorch/issues/25457,
# the DLLs need to be copied to avoid memory errors.
if (MSVC)
    file(GLOB TORCH_DLLS "${TORCH_INSTALL_PREFIX}/lib/*.dll")
    add_custom_command(TARGET chess_nn
            POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${TORCH_DLLS}
            $<TARGET_FILE_DIR:chess_nn>)
endif (MSVC)

add_subdirectory(src)
