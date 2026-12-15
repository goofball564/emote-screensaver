# emote-screensaver

A DVD-screensaver-style animation for streaming overlays. A single emote silhouette bounces
diagonally around a window with a flat gray background. It changes to a new vivid color on every
bounce and switches to a different emote every so often.

It is made to be captured in OBS and **chroma-keyed**:

- Every background pixel is exactly one RGB value (default `#808080`).
- The silhouette is one solid color with hard edges. It has no antialiasing or blending, so no
  pixel ever mixes the sprite color with the gray.

The emote's shape comes from the alpha channel of a PNG (e.g. a Twitch emote). The PNG's own
colors are ignored. There is no sound.

## Build

You need CMake 3.20 or newer and a C11 compiler. GLFW 3.4 is downloaded automatically during
configuration (so the first configure needs internet access). glad and stb_image are vendored in
`third_party/`.

### Linux

Install the X11/Wayland/OpenGL development packages GLFW needs:

```sh
# Debian/Ubuntu
sudo apt install build-essential cmake libwayland-dev libxkbcommon-dev xorg-dev libgl-dev
# Fedora
sudo dnf install gcc cmake wayland-devel libxkbcommon-devel libXcursor-devel libXi-devel \
    libXinerama-devel libXrandr-devel mesa-libGL-devel
# Arch
sudo pacman -S base-devel cmake wayland libxkbcommon libxcursor libxi libxinerama libxrandr mesa
```

Then:

```sh
cmake -S . -B build
cmake --build build
```

The program is `build/emote-screensaver`.

### macOS

Install the Xcode command line tools (`xcode-select --install`) and CMake (e.g. `brew install
cmake`), then:

```sh
cmake -S . -B build
cmake --build build
```

The program is `build/emote-screensaver`.

### Windows

Install Visual Studio 2022 (or the Build Tools) with the **Desktop development with C++**
workload, which includes CMake. In a *Developer PowerShell for VS*:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

The program is `build\Release\emote-screensaver.exe`.

### Tests

```sh
ctest --test-dir build --output-on-failure            # Linux/macOS
ctest --test-dir build -C Release --output-on-failure # Windows (multi-config generator)
```

## Add emotes

Put `.png` files (the extension can be any case) directly in the `assets/` folder. Subfolders are
not searched. Only the alpha channel is used, so any PNG with transparency works. Images of any
size or aspect ratio are scaled to fit the sprite square (224×224 by default) and centered.

- A file that can't be loaded, or is fully transparent, is skipped with a warning.
- If the folder is missing or has no loadable PNG, the program prints an error and exits.
- Emotes are loaded once at startup. Restart the program to pick up new files.

The `assets/` folder is git-ignored (except `.gitkeep`), so emote images are never committed. They
are usually third-party content, and this repository is public.

## Run

Run it from the repository root, so the default `assets` folder is found:

```sh
./build/emote-screensaver                  # Linux/macOS
.\build\Release\emote-screensaver.exe      # Windows
```

Relative paths (the `assets_dir` setting and the default config file) are resolved against the
**current working directory**, not the program's location. To run it from elsewhere, pass an
absolute path: `--assets-dir /path/to/emotes`.

Keys: **Esc** quits, **N** skips to the next emote right away.

The window is a fixed size and can't be resized. Exit codes: `0` normal exit or `--help`, `1`
missing or empty assets folder (or a window/OpenGL failure), `2` invalid configuration.

## Settings

Settings come from three places. Each one overrides the one before it:

1. Built-in defaults
2. The config file: `emote-screensaver.ini` in the current directory if it exists, or the file
   given with `--config <path>` (which must exist)
3. Command-line flags

| Config key        | Flag                | Default   | Meaning |
|-------------------|---------------------|-----------|---------|
| `width`           | `--width`           | `1920`    | Window width in pixels |
| `height`          | `--height`          | `1080`    | Window height in pixels |
| `sprite_size`     | `--sprite-size`     | `224`     | Size of the square each emote is fitted into, in pixels. Must fit in the window |
| `speed`           | `--speed`           | `200`     | Speed along the 45° diagonal, in pixels/second (about 141 px/s on each axis) |
| `switch_interval` | `--switch-interval` | `30`      | Seconds between emote switches |
| `background`      | `--background`      | `#808080` | Background (key) color, `#RRGGBB` |
| `alpha_threshold` | `--alpha-threshold` | `0.5`     | Pixels with alpha at or above this, in (0, 1], are drawn |
| `assets_dir`      | `--assets-dir`      | `assets`  | Folder with the `.png` emotes |

Flags work as `--speed 150` or `--speed=150`. `--help` lists all options with their defaults.
Unknown keys or flags and invalid values are errors that name the problem.

The config file uses `key = value` lines. Copy `emote-screensaver.example.ini`, which lists every key
with its default, to `emote-screensaver.ini` and edit it:

```ini
# Comments must be on their own line: '#' after a value is part of the value.
sprite_size = 300
speed = 150
background = #808080
```

### Details

- **Pixels and HiDPI.** Sizes and speed are in window coordinates. On macOS (Retina) and Wayland
  these are logical points, so a 224 px sprite looks the same size on a 2× display; the window
  just renders twice as many pixels. On Windows and X11 they are physical pixels, and display
  scaling is not applied. A 1920×1080 window is therefore exactly 1920×1080 pixels, which matches
  a 1920×1080 OBS canvas.
- **Bounces.** The collision box is the bounding box of the emote's visible pixels, not the padded
  square, so the silhouette visibly touches the walls. A corner hit counts as one bounce.
- **Colors.** Each new color has a random hue at least 60° away from the previous one, with
  saturation ≥ 0.8 and value ≥ 0.9. That keeps colors far from gray. If you choose a saturated
  background color (e.g. a green screen), sprite hues also stay at least 60° away from it.
- **Emote order.** A shuffled playlist: every emote plays once in random order, then the list
  reshuffles. The same emote never plays twice in a row. When it switches, the position, velocity
  and color carry on.

## OBS setup

1. Add a **Window Capture** source and select the `emote-screensaver` window. On Linux, use
   *Window Capture (Xcomposite)* or *Screen Capture (PipeWire)*. On macOS, use *macOS Screen
   Capture* in window mode.
2. Right-click the source → **Filters** → under *Effect Filters* add **Color Key**:
   - *Key Color Type*: **Custom Color**, set to **`#808080`** (or your `background` setting)
   - *Similarity*: **low**, e.g. 1–10. The background is exactly one value, so only exact
     matches need to be removed. Raise it only if a gray fringe appears.
   - *Smoothness*: 1 (lowest)
3. Keep the source at 1:1 scale if you can. If you scale it, right-click the source → **Scale
   Filtering** → **Point**. Bilinear or bicubic scaling blends the sprite edges with the gray, which
   leaves a fringe after keying.

On a Retina Mac, the captured window is twice the size in pixels (3840×2160 for the default
window). Scale it down to fit the canvas, again with *Point* filtering.

If the edges look soft even at 1:1, turn off forced antialiasing (MSAA/FXAA) for this program in
your GPU control panel. The program warns about this at startup if it detects a multisampled
framebuffer.

## Project layout

```
src/            program sources
  main.c          window, GL context, main loop, input (GLFW)
  render.c        shaders and drawing (OpenGL)
  config.c        defaults, INI file, flags
  physics.c       motion and bouncing
  bbox.c          visible-pixel bounding box, fitting into the sprite square
  color.c         vivid color picking
  playlist.c      shuffled playlist
  dirlist.c       listing .png files (Win32 / POSIX)
  emotes.c        loading PNG alpha with stb_image
  rng.c           PCG32 random numbers
tests/          unit tests (CTest), one executable per module
third_party/    glad (GL 3.3 core loader) and stb_image, with licenses
assets/         your emotes (git-ignored)
```

## License

MIT, see [LICENSE](LICENSE). Third-party code in `third_party/` keeps its own license: stb_image
is public domain/MIT, glad's generated loader is WTFPL/CC0 plus Apache-2.0 for Khronos-derived
content, and GLFW (downloaded at build time) is zlib.
