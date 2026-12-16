# CLAUDE.md

C11 + GLFW 3.4 + OpenGL 3.3 core program that shows a bouncing, single-color emote silhouette
(from a PNG, or a static or animated AVIF) over a flat background, for chroma keying in OBS. The
same code also builds with Emscripten into a WebAssembly + WebGL2 page for an OBS Browser Source.
See README.md for user-facing behavior.

## Non-negotiable rendering rules (keying safety)

Every change that touches drawing, the window, the framebuffer or colors must keep these true:

1. **The background is exactly one RGB value** (the `background` setting, default `#808080`) on
   every background pixel. That rules out gradients, vignettes, dithering, sRGB conversion,
   `GL_FRAMEBUFFER_SRGB`, MSAA, and translucent framebuffer alpha.
2. **The sprite is hard-edged**, in every animation frame. Every pixel is either exactly the
   sprite color or exactly the background. Edges come from the fragment shader's alpha threshold
   + `discard` with blending **off**. No antialiasing, no alpha-to-coverage, no blending. Every
   animation frame is its own `GL_R8` texture drawn with that same shader.
3. Each emote has one sprite rect (`App.fit`), shared by all its animation frames, and it is
   snapped to whole framebuffer pixels (origin and size rounded separately). So the sprite's size
   never changes while an emote is shown, a static emote's silhouette is identical in every
   frame, and each animation frame's silhouette is identical every time it is shown. Animation
   frames differ only by which texture is sampled.
4. Colors are passed as 8-bit values (`Rgb8`) divided by 255, so they reach the 8-bit framebuffer
   unchanged. Fragment alpha is always 1.0.

The window hints in `main.c` (`create_window`) and the `glDisable` calls in `render_init` enforce
this. Don't remove them. When verifying a change, read back pixels from a screenshot and check
that only two distinct colors exist (see "Manual check").

### Web build (same rules, plus these)

5. The WebGL2 context (`create_context` in `main_web.c`) is requested with `antialias`, `depth`,
   `stencil` and `preserveDrawingBuffer` off and `alpha` off in opaque mode. Keep it that way.
   `GL_MULTISAMPLE` and `GL_FRAMEBUFFER_SRGB` don't exist in WebGL2, so their `glDisable` calls
   sit behind `#ifndef __EMSCRIPTEN__`. Keep them for the desktop.
6. **Every canvas pixel is one device pixel.** `web/shell.html` sizes the canvas backing store from
   `ResizeObserver` `devicePixelContentBoxSize` (fallback: round(CSS size × DPR)). The size is
   applied at the start of the next frame (`emote_web_resize`), so the canvas is never cleared
   after a frame was drawn. No CSS transforms. The page has no margins or scrollbars, and its
   background is the key color.
7. **Transparent mode is the one exception to rule 1** (`background=transparent`, web only:
   `Config.background_transparent`). There the context has `alpha: true,
   premultipliedAlpha: true`, the clear color is (0,0,0,0) and the page background is
   transparent. Every pixel is either fully transparent or exactly the sprite color at alpha 1.
   On the desktop, `transparent` is a configuration error.

## Layout

- `src/` — `emote_core` (static library, **no GL/GLFW/HTML5 includes**, unit-tested): `app`
  (per-frame logic shared by desktop and web), `config`, `physics`, `bbox`, `color`, `playlist`,
  `dirlist`, `emotes`, `rng`. Platform code lives only in `main.c` (desktop, GLFW),
  `main_web.c` (web, Emscripten `html5.h`) and `render.c` (GL 3.3 core / WebGL2, selected with
  `#ifdef __EMSCRIPTEN__`). Both entry points call `app_frame` and `app_sprite_rect`, and pass
  `app.current` and `app.frame` to `render_frame`. Don't copy frame logic (switching, animation
  timing) into them.
- `Emote` (`emotes.h`) holds `frame_count` frames of 8-bit alpha in one buffer
  (`emote_frame_alpha`), each frame's stored duration, and one collision `box`: the union of all
  frames' visible pixels. A PNG or static AVIF is one frame. Durations are stored raw;
  `app_frame_duration` applies the 0.1 s minimum.
- Dependencies fetched at configure time (`CMakeLists.txt`, `FetchContent`, URL + SHA256), all
  **desktop only**: GLFW, libavif and libaom (decode-only, generic C target, no asm, no C++
  compiled). libaom is declared before libavif so libavif's `AVIF_CODEC_AOM=LOCAL` module uses
  our pinned archive. On the desktop libavif is linked into `emote_core` and
  `EMOTE_HAVE_LIBAVIF` is defined (PUBLIC, so the tests see it); `emotes.c` compiles its libavif
  code only under that define.
- **AVIF on the web** is decoded by the browser, not libaom: `emotes_load_dir` takes an
  `EmoteAvifDecoder` (NULL = libavif). `main()` in `main_web.c` asks `web/shell.html`
  (`emoteAvif`, WebCodecs `ImageDecoder`) to decode every AVIF in parallel and returns. When all
  are done, the page calls `emote_web_start()`, which runs `emotes_load_dir` with a decoder that
  copies the page's results into the heap (`ui_take_avif`). Then it creates the context, uploads
  and starts the main loop. The threshold, box and skip warnings stay in C. Without
  `ImageDecoder`, AVIFs are skipped with a warning; PNGs still load. The browser's alpha matches
  libaom's byte for byte (checked on real emotes). Keep the page working without special headers
  (no SharedArrayBuffer, threads or COOP/COEP).
- The web page and the web tests link with `-sSTACK_SIZE=1MB` (`EMOTE_WEB_STACK_SIZE`). It was
  added because libaom overflowed Emscripten's 64 KB default (silent memory corruption); libaom is
  no longer in the web build, but keep it. The web tests also use `-sSTACK_OVERFLOW_CHECK=2` so an
  overflow aborts.
- `web/shell.html` — the page around the canvas: query → `argv` pairs (parsed in C by
  `config_load_pairs`), canvas sizing, the error element, AVIF decoding (`emoteAvif`). Keep page
  JS here. `main_web.c` has only the thin `EM_JS` calls into it. In `EM_JS` bodies, use
  double-quoted strings and no `===`/`!==` (the C preprocessor and clang-format treat them as C
  tokens).
- `tests/test_<module>.c` — one CTest executable per module. They use the `CHECK*` macros in
  `tests/test_util.h`, not `assert` (which `NDEBUG` disables in Release builds, i.e. in CI).
  `tests/test_fs.h` has temp-file helpers. Tests run in the build dir and create `tmp_*` files
  there. `tests/avif_fixtures.h` holds synthetic AVIFs as byte arrays; regenerate it with
  `sh tests/gen_avif_fixtures.sh` (ImageMagick, avifenc), never by hand.
- `third_party/` — vendored glad (generated, GL 3.3 core, no extensions; not compiled for the
  web) and stb_image (pinned commit). Don't edit these; regenerate/re-download (see the README in
  each folder). They're excluded from clang-format and compiled without our warning flags.
- `assets/` — user emotes, git-ignored except `.gitkeep`. **Never commit images there** (the repo
  is public and emotes are third-party content).

## Commands

```sh
cmake -S . -B build                     # configure (CMake >= 3.28, Perl; fetches GLFW 3.4,
                                        # libavif 1.4.2, libaom 3.15.3, pinned by SHA256)
cmake --build build                     # build
ctest --test-dir build --output-on-failure
cmake -S . -B build -DEMOTE_WERROR=ON   # warnings as errors (what CI uses)
clang-format -i src/*.[ch] tests/*.[ch] # format (CI pins clang-format 23.1.5)
```

On multi-config generators (MSVC), add `--config Release` to the build and `-C Release` to ctest.

Web build (emsdk 7.0.5 activated, as in CI):

```sh
emcmake cmake -S . -B build-web -DEMOTE_WERROR=ON   # add -DEMOTE_WEB_ASSETS_DIR=<dir> for test images
cmake --build build-web                             # -> build-web/index.{html,js,wasm,data}
ctest --test-dir build-web --output-on-failure      # unit tests under node (NODERAWFS)
python3 -m http.server 8000 --bind 127.0.0.1 --directory build-web
```

Tests that differ by platform use `#ifdef __EMSCRIPTEN__` (e.g. `background = transparent`).

## Conventions

- C11, no extensions (`CMAKE_C_EXTENSIONS OFF`). POSIX functions need `_POSIX_C_SOURCE` defined at
  the top of the file (see `dirlist.c`). Platform code goes behind `#ifdef _WIN32` or
  `#ifdef __EMSCRIPTEN__`.
- Warning-clean at `-Wall -Wextra` (GCC/Clang) and `/W4` (MSVC). Use explicit casts for
  int/size_t/double/float conversions, since MSVC `/W4` warns about implicit narrowing.
- **No new dependencies** without asking the project owner. Small utilities (parsers, shims) are
  written in-tree.
- Anything random takes an `Rng *` so tests can seed it.
- Simulation works in window coordinates. Only `main.c` converts to framebuffer pixels (HiDPI:
  `glViewport` uses the framebuffer size).
- Every setting exists as both a config key (`snake_case`) and a flag (`--kebab-case`), defined
  once in the `KEYS` table in `config.c`. Keep `emote-screensaver.example.ini`, the README
  settings table, and `--help` in sync when adding one.
- Error messages name the problem (file:line for config files). Exit codes: 0 ok/help, 1 runtime
  (assets, GL), 2 configuration.
- Formatting: `.clang-format` (LLVM base, 4-space indent, 100 columns).
- Commits: Conventional Commits (`feat:`, `fix:`, `perf:`, `docs:`, `test:`, `build:`, `ci:`,
  `chore:`).

## Manual check (Linux, headless)

```sh
Xvfb :99 -screen 0 2400x1400x24 &
env -u WAYLAND_DISPLAY DISPLAY=:99 ./build/emote-screensaver --assets-dir /tmp/test-emotes &
import -window "$(DISPLAY=:99 xdotool search --name '^emote-screensaver$')" -display :99 shot.png
# Expect exactly 2 distinct colors: the background and one sprite color.
# For an animated AVIF, take several shots while it shows: each has 2 colors, the shapes differ.
DISPLAY=:99 xdotool key --window <id> n       # next emote; Escape quits
```

Generate test images (PNG, static and animated AVIF with avifenc) in a temp folder, never in
`assets/`.

Web: build with `-DEMOTE_WEB_ASSETS_DIR=<temp folder>`, serve over HTTP, and screenshot in headless
Chrome at several devicePixelRatio values. Use `--force-device-scale-factor`, **not** CDP
`deviceScaleFactor` emulation, because emulation doesn't change `devicePixelContentBoxSize` and
hides 1:1 errors. Check that the screenshot has exactly two colors and that its size equals
`canvas.width × canvas.height`. For `?background=transparent`, every pixel must be alpha 0 or the
sprite color at alpha 255. AVIF decoding is the browser's here, so also compare the decoded alpha
with the desktop's when that path changes, and check the page with `ImageDecoder` removed (CDP
`Page.addScriptToEvaluateOnNewDocument` with `delete window.ImageDecoder`): AVIFs are skipped,
PNGs shown.
