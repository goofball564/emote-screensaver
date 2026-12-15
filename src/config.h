/* Settings: built-in defaults -> config file -> command-line flags. */
#ifndef EMOTE_CONFIG_H
#define EMOTE_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define CONFIG_DEFAULT_PATH "emote-screensaver.ini"
#define CONFIG_PATH_MAX 1024

typedef struct Rgb8 {
    uint8_t r, g, b;
} Rgb8;

typedef struct Config {
    int width;              /* window width, window coordinates */
    int height;             /* window height, window coordinates */
    int sprite_size;        /* sprite square edge, window coordinates */
    double speed;           /* diagonal speed, window coordinates per second */
    double switch_interval; /* seconds between emote switches */
    Rgb8 background;        /* exact background color (the chroma key) */
    /* Web build only: background = transparent (then `background` is unused). */
    int background_transparent;
    double alpha_threshold; /* alpha >= threshold is drawn, in (0, 1] */
    char assets_dir[CONFIG_PATH_MAX];
} Config;

typedef enum ConfigStatus {
    CONFIG_OK = 0,
    CONFIG_HELP,  /* --help was given: print usage and exit 0 */
    CONFIG_ERROR, /* err holds a message naming the problem */
} ConfigStatus;

void config_defaults(Config *cfg);

/* Set one key (INI key name, e.g. "sprite_size") from a string value.
 * Returns 0 on success, -1 on error (unknown key or invalid value). */
int config_set(Config *cfg, const char *key, const char *value, char *err, size_t errlen);

/* Parse INI text. source names the file in error messages. 0 on success. */
int config_parse_ini(Config *cfg, const char *text, const char *source, char *err, size_t errlen);

/* Cross-field checks (e.g. sprite fits in the window). 0 on success. */
int config_validate(const Config *cfg, char *err, size_t errlen);

/* Full load: defaults, then the config file (--config <path>, which must
 * exist, or default_path, which is optional), then the remaining flags,
 * then validation. argv[0] is skipped. */
ConfigStatus config_load(Config *cfg, int argc, char **argv, const char *default_path, char *err,
                         size_t errlen);

/* Web build: settings from URL query parameters. kv holds count key/value
 * pairs as kv[0], kv[1], kv[2], ... (already URL-decoded). Starts from the
 * defaults; later pairs win. width and height are ignored with a warning on
 * `warn` (may be NULL); assets_dir and config are errors. No cross-field
 * validation: the page size is only known at run time. 0 on success, else -1
 * with a message naming the parameter in err. */
int config_load_pairs(Config *cfg, int count, char **kv, FILE *warn, char *err, size_t errlen);

int config_parse_hex_color(const char *s, Rgb8 *out);

void config_print_usage(FILE *out, const char *prog);

#endif
