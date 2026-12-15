/* The single translation unit that compiles stb_image (vendored, built
 * without our warning flags). */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_WINDOWS_UTF8 /* stbi_load() takes UTF-8 paths on Windows too */
#include "stb_image.h"
