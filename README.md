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

There are two builds from the same code: a desktop program (captured with Window Capture) and a
[web page](#web-build) (WebAssembly + WebGL2) for an OBS **Browser Source**, which can also use a
transparent background instead of a key color.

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
| `background`      | `--background`      | `#808080` | Background (key) color, `#RRGGBB`. `transparent` is accepted only in the [web build](#web-build) |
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

## Web build

The web build runs the same screensaver in a page, compiled with
[Emscripten](https://emscripten.org) to WebAssembly and WebGL2. It is made for an OBS **Browser
Source**. It is just as safe to key as the desktop program, and it can also draw on a transparent
background so no keying is needed at all.

### Build it

Install the Emscripten SDK (see the
[instructions](https://emscripten.org/docs/getting_started/downloads.html); CI uses 7.0.5):

```sh
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install 7.0.5
./emsdk activate 7.0.5
source ./emsdk_env.sh        # in every new shell (emsdk_env.bat / .ps1 on Windows)
```

Then, from the repository root:

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
ctest --test-dir build-web --output-on-failure   # optional: unit tests under node
```

GLFW is not downloaded for this build. The page is `build-web/index.html`, next to `index.js`,
`index.wasm` and `index.data` (the emotes). These four files are all you need. Copy them anywhere.

**Emotes are baked in at build time.** The `.png` files directly in `assets/` are packed into
`index.data`. To use another folder, configure with
`-DEMOTE_WEB_ASSETS_DIR=/path/to/emotes`. After adding, removing or changing images, run
`cmake --build build-web` again. If the folder has no PNGs the build still works, and the page
shows an error saying there are no emotes.

### Serve it

The page loads `index.wasm` and `index.data` with `fetch`, which browsers block for `file://`
pages. Serve the folder over HTTP instead, for example:

```sh
python3 -m http.server 8000 --bind 127.0.0.1 --directory build-web
# then open http://127.0.0.1:8000/
```

(`emrun build-web/index.html`, from the SDK, works too.)

### Settings (URL query)

Settings are URL query parameters with the [config key](#settings) names, for example
`http://127.0.0.1:8000/?speed=150&sprite_size=300&background=%2300FF00`. Write `#` as `%23`.
Values are checked exactly like on the desktop: an unknown parameter or an invalid value stops the
page with an error that names it.

- `sprite_size`, `speed`, `switch_interval`, `background` and `alpha_threshold` work as on the
  desktop.
- `background=transparent` (any case) draws on a fully transparent page. Every pixel is then
  either fully transparent or exactly the sprite color at full opacity. The sprite colors no
  longer avoid a background hue.
- `width` and `height` are ignored, with a warning in the browser console. The page always fills
  the browser window (the Browser Source size).
- `assets_dir` and `config` are errors, since the emotes are baked in and there is no config file.

If the window is smaller than the sprite square, the page shows an error until it is resized to
be large enough. Errors appear as text on the page and in the browser console.

Keys: **N** skips to the next emote. Esc does nothing in the web build.

Sizes and speed are in CSS pixels. On a display with a scale factor (devicePixelRatio) other than
1, the page draws at the full device resolution, and every canvas pixel is exactly one screen
pixel.

### OBS Browser Source

1. Serve the page over HTTP (see above) and keep the server running while OBS uses it.
2. Add a **Browser** source. Untick **Local file** and set the **URL** to the page, including any
   settings, e.g. `http://127.0.0.1:8000/?background=transparent`.
3. Set **Width** and **Height** to the size you want (e.g. 1920 × 1080).
4. Keep the source at **1:1 scale**. If you scale it, right-click → **Scale Filtering** →
   **Point**.

Then either:

- **Opaque (default):** add a **Color Key** filter with the same settings as in
  [OBS setup](#obs-setup) (custom color `#808080` or your `background`, low similarity,
  smoothness 1).
- **Transparent (`?background=transparent`):** add **no** key filter. The background is already
  transparent and the sprite edges are hard.

To skip an emote, right-click the source → **Interact** and press **N**.

The **Local file** checkbox has not been tested. OBS serves local files over its own `http://`
scheme, so it may work, but an HTTP server is the reliable route.

## Project layout

```
src/            program sources
  main.c          desktop: window, GL context, main loop, input (GLFW)
  main_web.c      web: WebGL2 context, main loop, input (Emscripten html5.h)
  app.c           per-frame logic shared by both: switching, motion, colors, sprite rect
  render.c        shaders and drawing (OpenGL 3.3 / WebGL2)
  config.c        defaults, INI file, flags, URL query (web)
  physics.c       motion and bouncing
  bbox.c          visible-pixel bounding box, fitting into the sprite square
  color.c         vivid color picking
  playlist.c      shuffled playlist
  dirlist.c       listing .png files (Win32 / POSIX)
  emotes.c        loading PNG alpha with stb_image
  rng.c           PCG32 random numbers
tests/          unit tests (CTest), one executable per module (run under node for the web build)
web/            shell.html: the web page around the canvas (sizing, error text)
third_party/    glad (GL 3.3 core loader) and stb_image, with licenses
assets/         your emotes (git-ignored)
```

## License

MIT, see [LICENSE](LICENSE). Third-party code in `third_party/` keeps its own license: stb_image
is public domain/MIT, glad's generated loader is WTFPL/CC0 plus Apache-2.0 for Khronos-derived
content, and GLFW (downloaded at build time for the desktop build) is zlib.
