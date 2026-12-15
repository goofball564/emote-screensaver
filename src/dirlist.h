/* List the .png files directly inside a directory (Win32 / POSIX). */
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

/* Case-insensitive ".png" extension check on a file name. */
int dirlist_has_png_extension(const char *name);

/* Regular files with a .png extension (any case), not recursive. */
DirListStatus dirlist_png(const char *dir, PathList *out);

void pathlist_free(PathList *list);

/* Current working directory (UTF-8), for error messages. 0 on success. */
int dirlist_cwd(char *buf, size_t len);

#endif
