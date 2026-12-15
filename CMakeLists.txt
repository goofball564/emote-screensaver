cmake_minimum_required(VERSION 3.20)
project(emote_screensaver VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(EMOTE_WERROR "Treat compiler warnings as errors (on in CI)" OFF)

# --- Dependencies -----------------------------------------------------------

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  glfw
  URL https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip
  URL_HASH SHA256=b5ec004b2712fd08e8861dc271428f048775200a2df719ccf575143ba749a3e9
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(glfw)

# Vendored, compiled without our warning flags.
add_library(glad STATIC third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_library(stb_image STATIC src/stb_image_impl.c)
target_include_directories(stb_image PUBLIC third_party/stb)

# --- Our code ---------------------------------------------------------------

function(emote_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 $<$<BOOL:${EMOTE_WERROR}>:/WX>)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra $<$<BOOL:${EMOTE_WERROR}>:-Werror>)
  endif()
endfunction()

# Everything testable: no GL, no GLFW.
add_library(emote_core STATIC
  src/app.c
  src/bbox.c
  src/color.c
  src/config.c
  src/dirlist.c
  src/emotes.c
  src/physics.c
  src/playlist.c
  src/rng.c
)
target_include_directories(emote_core PUBLIC src)
target_link_libraries(emote_core PUBLIC stb_image)
if(NOT MSVC)
  target_link_libraries(emote_core PUBLIC m)
endif()
emote_warnings(emote_core)

add_executable(emote-screensaver src/main.c src/render.c)
target_link_libraries(emote-screensaver PRIVATE emote_core glad glfw)
emote_warnings(emote-screensaver)

# --- Tests ------------------------------------------------------------------

enable_testing()
foreach(name bbox color config dirlist emotes physics playlist)
  add_executable(test_${name} tests/test_${name}.c)
  target_link_libraries(test_${name} PRIVATE emote_core)
  emote_warnings(test_${name})
  add_test(NAME ${name} COMMAND test_${name})
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
