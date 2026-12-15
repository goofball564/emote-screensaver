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

# Web build (emcmake cmake ...): WebGL2 through Emscripten's html5.h, so no
# GLFW and no glad.
if(NOT EMSCRIPTEN)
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
endif()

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

if(NOT EMSCRIPTEN)
  add_executable(emote-screensaver src/main.c src/render.c)
  target_link_libraries(emote-screensaver PRIVATE emote_core glad glfw)
  emote_warnings(emote-screensaver)
else()
  # Output: index.html + index.js + index.wasm (+ index.data with the emotes).
  add_executable(emote-screensaver src/main_web.c src/render.c)
  set_target_properties(emote-screensaver PROPERTIES OUTPUT_NAME index SUFFIX .html)
  target_link_libraries(emote-screensaver PRIVATE emote_core)
  emote_warnings(emote-screensaver)
  set(EMOTE_SHELL ${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html)
  target_link_options(emote-screensaver PRIVATE
    -sMIN_WEBGL_VERSION=2
    -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web
    "-sEXPORTED_FUNCTIONS=_main,_emote_web_resize"
    --shell-file ${EMOTE_SHELL}
  )

  # Emotes are baked in: the .png files directly in this folder are copied to
  # a staging folder and preloaded as /assets (the default assets_dir, since
  # the working directory is /). The glob is re-checked on every build, and
  # the staging folder is rebuilt from scratch when the file list changes.
  set(EMOTE_WEB_ASSETS_DIR "${CMAKE_SOURCE_DIR}/assets" CACHE PATH
      "Folder whose .png files are baked into the web build")
  file(GLOB EMOTE_WEB_PNGS CONFIGURE_DEPENDS "${EMOTE_WEB_ASSETS_DIR}/*.[pP][nN][gG]")
  list(SORT EMOTE_WEB_PNGS)
  set(EMOTE_WEB_STAGE ${CMAKE_CURRENT_BINARY_DIR}/web_assets)
  file(REMOVE_RECURSE ${EMOTE_WEB_STAGE})
  file(MAKE_DIRECTORY ${EMOTE_WEB_STAGE})
  if(EMOTE_WEB_PNGS)
    # Copied at build time, so an edited image is picked up by the next build.
    add_custom_target(emote_web_assets
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${EMOTE_WEB_PNGS} ${EMOTE_WEB_STAGE}
      COMMENT "Staging emotes for the web build"
      VERBATIM)
    add_dependencies(emote-screensaver emote_web_assets)
    target_link_options(emote-screensaver PRIVATE "--preload-file=${EMOTE_WEB_STAGE}@/assets")
  else()
    # file_packager refuses an empty folder: preload nothing. The page then
    # reports that there are no emotes.
    file(REMOVE ${CMAKE_CURRENT_BINARY_DIR}/index.data)
  endif()
  list(LENGTH EMOTE_WEB_PNGS EMOTE_WEB_PNG_COUNT)
  message(STATUS "Web build: ${EMOTE_WEB_PNG_COUNT} emote(s) from ${EMOTE_WEB_ASSETS_DIR}")
  set_target_properties(emote-screensaver PROPERTIES
    LINK_DEPENDS "${EMOTE_SHELL};${EMOTE_WEB_PNGS}")
endif()

# --- Tests ------------------------------------------------------------------

enable_testing()
foreach(name app bbox color config dirlist emotes physics playlist)
  add_executable(test_${name} tests/test_${name}.c)
  target_link_libraries(test_${name} PRIVATE emote_core)
  emote_warnings(test_${name})
  if(EMSCRIPTEN)
    # Run under node (CMAKE_CROSSCOMPILING_EMULATOR) with the real file system
    # for the tmp_* files, and pass main's return value on as the exit code.
    target_link_options(test_${name} PRIVATE -sNODERAWFS=1 -sEXIT_RUNTIME=1 -sENVIRONMENT=node)
  endif()
  add_test(NAME ${name} COMMAND test_${name})
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
