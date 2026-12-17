cmake_minimum_required(VERSION 3.28)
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

# AVIF decoding on the desktop: libavif with libaom as the AV1 decoder,
# decode-only, static, built from pinned release archives without our warning
# flags. The web build decodes AVIFs with the browser (ImageDecoder in
# web/shell.html) and fetches neither. libaom is declared here first, so
# libavif's AVIF_CODEC_AOM=LOCAL module (which declares the same name, `libaom`,
# by git tag) builds this hash-checked archive instead. libavif's module also undoes
# libaom's changes to the global CMAKE_C_FLAGS_<CONFIG>.
# libaom: generic C target (no assembly, so no NASM; no C++ sources), single
# threaded. Its build needs Perl, and its project() looks for a C++ compiler,
# but nothing is compiled as C++. EXCLUDE_FROM_ALL: only what we link is built.
if(NOT EMSCRIPTEN)
FetchContent_Declare(
  libaom
  URL https://storage.googleapis.com/aom-releases/libaom-3.15.3.tar.gz
  URL_HASH SHA256=12c01dc731ed7b5a999e28120b45bf58a002ba3435a4ba2cfbc1e084a27c9c04
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  EXCLUDE_FROM_ALL
)
set(AOM_TARGET_CPU generic CACHE STRING "" FORCE)
set(CONFIG_MULTITHREAD 0 CACHE STRING "" FORCE)
set(CONFIG_RUNTIME_CPU_DETECT 0 CACHE STRING "" FORCE)

set(BUILD_SHARED_LIBS OFF)
set(AVIF_CODEC_AOM LOCAL CACHE STRING "" FORCE)
set(AVIF_CODEC_AOM_DECODE ON CACHE BOOL "" FORCE)
set(AVIF_CODEC_AOM_ENCODE OFF CACHE BOOL "" FORCE)
set(AVIF_LIBYUV OFF CACHE STRING "" FORCE)
set(AVIF_LIBSHARPYUV OFF CACHE STRING "" FORCE)
set(AVIF_JPEG OFF CACHE STRING "" FORCE)
set(AVIF_ZLIBPNG OFF CACHE STRING "" FORCE)
set(AVIF_LIBXML2 OFF CACHE STRING "" FORCE)
set(AVIF_BUILD_APPS OFF CACHE BOOL "" FORCE)
set(AVIF_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(AVIF_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  libavif
  URL https://github.com/AOMediaCodec/libavif/archive/refs/tags/v1.4.2.tar.gz
  URL_HASH SHA256=2b645287340ba5a631d268b551dc2d72bd73ac33335962dd36dcdb6d8366921d
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(libavif)
endif()

# Web build (emcmake cmake ...): WebGL2 through Emscripten's html5.h, so no
# GLFW and no glad.
if(NOT EMSCRIPTEN)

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

# Web build: a 1 MB stack instead of Emscripten's 64 KB default. It was added
# for libaom's AV1 decoder, which overflowed 64 KB on real animated AVIFs and
# silently corrupted memory; the web build no longer links libaom, but the
# headroom is kept (1 MB is the default main-thread stack on Windows). Also
# used by the tests, with STACK_OVERFLOW_CHECK=2 so an overflow aborts.
set(EMOTE_WEB_STACK_SIZE "-sSTACK_SIZE=1MB")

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
if(NOT EMSCRIPTEN)
  target_link_libraries(emote_core PUBLIC avif)
  # emotes.c decodes AVIFs itself only where libavif is linked; the tests
  # use it too.
  target_compile_definitions(emote_core PUBLIC EMOTE_HAVE_LIBAVIF)
endif()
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
    ${EMOTE_WEB_STACK_SIZE}
    -sENVIRONMENT=web
    "-sEXPORTED_FUNCTIONS=_main,_emote_web_resize,_emote_web_start,_malloc,_free"
    --shell-file ${EMOTE_SHELL}
  )

  # Emotes are baked in: the .png and .avif files directly in this folder are
  # copied to a staging folder and preloaded as /assets (the default
  # assets_dir, since the working directory is /). The glob is re-checked on
  # every build, and the staging folder is rebuilt from scratch when the file
  # list changes.
  set(EMOTE_WEB_ASSETS_DIR "${CMAKE_SOURCE_DIR}/assets" CACHE PATH
      "Folder whose .png and .avif files are baked into the web build")
  file(GLOB EMOTE_WEB_IMAGES CONFIGURE_DEPENDS
       "${EMOTE_WEB_ASSETS_DIR}/*.[pP][nN][gG]"
       "${EMOTE_WEB_ASSETS_DIR}/*.[aA][vV][iI][fF]")
  list(SORT EMOTE_WEB_IMAGES)
  set(EMOTE_WEB_STAGE ${CMAKE_CURRENT_BINARY_DIR}/web_assets)
  file(REMOVE_RECURSE ${EMOTE_WEB_STAGE})
  file(MAKE_DIRECTORY ${EMOTE_WEB_STAGE})
  if(EMOTE_WEB_IMAGES)
    # Copied at build time, so an edited image is picked up by the next build.
    add_custom_target(emote_web_assets
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${EMOTE_WEB_IMAGES} ${EMOTE_WEB_STAGE}
      COMMENT "Staging emotes for the web build"
      VERBATIM)
    add_dependencies(emote-screensaver emote_web_assets)
    target_link_options(emote-screensaver PRIVATE "--preload-file=${EMOTE_WEB_STAGE}@/assets")
  else()
    # file_packager refuses an empty folder: preload nothing. The page then
    # reports that there are no emotes.
    file(REMOVE ${CMAKE_CURRENT_BINARY_DIR}/index.data)
  endif()
  list(LENGTH EMOTE_WEB_IMAGES EMOTE_WEB_IMAGE_COUNT)
  message(STATUS "Web build: ${EMOTE_WEB_IMAGE_COUNT} emote(s) from ${EMOTE_WEB_ASSETS_DIR}")
  set_target_properties(emote-screensaver PROPERTIES
    LINK_DEPENDS "${EMOTE_SHELL};${EMOTE_WEB_IMAGES}")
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
    # Same stack as the page; STACK_OVERFLOW_CHECK=2 makes an overflow abort
    # the test instead of silently corrupting memory.
    target_link_options(test_${name} PRIVATE -sNODERAWFS=1 -sEXIT_RUNTIME=1 -sENVIRONMENT=node
                        ${EMOTE_WEB_STACK_SIZE} -sSTACK_OVERFLOW_CHECK=2)
  endif()
  add_test(NAME ${name} COMMAND test_${name})
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
