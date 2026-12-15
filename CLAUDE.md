# CLAUDE.md

C11 + GLFW 3.4 + OpenGL 3.3 core program that shows a bouncing, single-color emote silhouette
over a flat background, for chroma keying in OBS. See README.md for user-facing behavior.

## Non-negotiable rendering rules (keying safety)

Every change that touches drawing, the window, the framebuffer or colors must keep these true:

1. **The background is exactly one RGB value** (the `background` setting, default `#808080`) on
   every background pixel. That rules out gradients, vignettes, dithering, sRGB conversion,
   `GL_FRAMEBUFFER_SRGB`, MSAA, and translucent framebuffer alpha.
2. **The sprite is hard-edged.** Every pixel is either exactly the sprite color or exactly the
   background. Edges come from the fragment shader's alpha threshold + `discard` with blending
   **off**. No antialiasing, no alpha-to-coverage, no blending.
3. The sprite rect is snapped to whole framebuffer pixels (origin and size rounded separately) so
   the silhouette's shape is identical in every frame.
4. Colors are passed as 8-bit values (`Rgb8`) divided by 255, so they reach the 8-bit framebuffer
   unchanged. Fragment alpha is always 1.0.

The window hints in `main.c` (`create_window`) and the `glDisable` calls in `render_init` enforce
this. Don't remove them. When verifying a change, read back pixels from a screenshot and check
that only two distinct colors exist (see "Manual check").

## Layout

- `src/` — `emote_core` (static library, **no GL/GLFW includes**, unit-tested): `config`,
  `physics`, `bbox`, `color`, `playlist`, `dirlist`, `emotes`, `rng`. GL/GLFW code lives only in
  `main.c` and `render.c`.
- `tests/test_<module>.c` — one CTest executable per module. They use the `CHECK*` macros in
  `tests/test_util.h`, not `assert` (which `NDEBUG` disables in Release builds, i.e. in CI).
  `tests/test_fs.h` has temp-file helpers. Tests run in the build dir and create `tmp_*` files
  there.
- `third_party/` — vendored glad (generated, GL 3.3 core, no extensions) and stb_image (pinned
  commit). Don't edit these; regenerate/re-download (see the README in each folder). They're
  excluded from clang-format and compiled without our warning flags.
- `assets/` — user emotes, git-ignored except `.gitkeep`. **Never commit images there** (the repo
  is public and emotes are third-party content).

## Commands

```sh
cmake -S . -B build                     # configure (fetches GLFW 3.4, pinned by SHA256)
cmake --build build                     # build
ctest --test-dir build --output-on-failure
cmake -S . -B build -DEMOTE_WERROR=ON   # warnings as errors (what CI uses)
clang-format -i src/*.[ch] tests/*.[ch] # format (CI pins clang-format 23.1.5)
```

On multi-config generators (MSVC), add `--config Release` to the build and `-C Release` to ctest.

## Conventions

- C11, no extensions (`CMAKE_C_EXTENSIONS OFF`). POSIX functions need `_POSIX_C_SOURCE` defined at
  the top of the file (see `dirlist.c`). Platform code goes behind `#ifdef _WIN32`.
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
- Commits: Conventional Commits (`feat:`, `fix:`, `docs:`, `test:`, `build:`, `ci:`, `chore:`).

## Manual check (Linux, headless)

```sh
Xvfb :99 -screen 0 2400x1400x24 &
env -u WAYLAND_DISPLAY DISPLAY=:99 ./build/emote-screensaver --assets-dir /tmp/test-emotes &
import -window "$(DISPLAY=:99 xdotool search --name '^emote-screensaver$')" -display :99 shot.png
# Expect exactly 2 distinct colors: the background and one sprite color.
DISPLAY=:99 xdotool key --window <id> n       # next emote; Escape quits
```

Generate test PNGs in a temp folder, never in `assets/`.
