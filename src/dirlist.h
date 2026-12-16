/* List the emote images (.png, .avif) directly inside a directory, and read
 * files with UTF-8 paths (Win32 / POSIX). */
#ifndef EMOTE_DIRLIST_H
#define EMOTE_DIRLIST_H

#include <stddef.h>

typedef enum DirListStatus {
    DIRLIST_OK = 0,
    DIRLIST_NOT_FOUND,
    DIRLIST_NOT_A_DIR,
    DIRLIST_ERROR,
} DirListStatus;

typedef struct PathList {
    char **paths; /* UTF-8, "dir/name.png", sorted by byte order */
    int count;
} PathList;

/* Case-insensitive ".avif" extension check on a file name. */
int dirlist_has_avif_extension(const char *name);

/* Case-insensitive ".png" or ".avif" extension check on a file name. */
int dirlist_has_image_extension(const char *name);

/* Regular files with a .png or .avif extension (any case), not recursive. */
DirListStatus dirlist_images(const char *dir, PathList *out);

/* Read a whole file (UTF-8 path, also on Windows) into a malloc'd buffer.
 * 0 on success (free *data); -1 on failure. */
int dirlist_read_file(const char *path, unsigned char **data, size_t *len);

void pathlist_free(PathList *list);

/* Current working directory (UTF-8), for error messages. 0 on success. */
int dirlist_cwd(char *buf, size_t len);

#endif
