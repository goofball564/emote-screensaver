#include "test_fs.h"

#include "dirlist.h"
#include "test_util.h"

#define DIR "tmp_dirlist_test"

static void cleanup(void) {
    remove(DIR "/a.png");
    remove(DIR "/B.PNG");
    remove(DIR "/c.Png");
    remove(DIR "/d.txt");
    remove(DIR "/png");
    remove(DIR "/e.png.bak");
    remove(DIR "/sub.png/inner.png");
    fs_rmdir(DIR "/sub.png");
    fs_rmdir(DIR);
}

static void test_extension(void) {
    CHECK(dirlist_has_png_extension("a.png"));
    CHECK(dirlist_has_png_extension("a.PNG"));
    CHECK(dirlist_has_png_extension("a.pNg"));
    CHECK(dirlist_has_png_extension(".png"));
    CHECK(!dirlist_has_png_extension("png"));
    CHECK(!dirlist_has_png_extension("a.png.bak"));
    CHECK(!dirlist_has_png_extension("a.jpg"));
    CHECK(!dirlist_has_png_extension("a_png"));
    CHECK(!dirlist_has_png_extension(""));
}

static void test_lists_png_files_only(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_mkdir(DIR "/sub.png"), 0); /* a folder named like a png */
    CHECK_INT_EQ(fs_write_text(DIR "/a.png", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/B.PNG", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/c.Png", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/d.txt", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/png", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/e.png.bak", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/sub.png/inner.png", "x"), 0); /* not recursed */

    PathList list;
    CHECK_INT_EQ(dirlist_png(DIR, &list), DIRLIST_OK);
    CHECK_INT_EQ(list.count, 3);
    if (list.count == 3) {
        /* Sorted by byte order: uppercase first. */
        CHECK(strcmp(list.paths[0], DIR "/B.PNG") == 0);
        CHECK(strcmp(list.paths[1], DIR "/a.png") == 0);
        CHECK(strcmp(list.paths[2], DIR "/c.Png") == 0);
    }
    pathlist_free(&list);

    /* A trailing separator does not double up. */
    CHECK_INT_EQ(dirlist_png(DIR "/", &list), DIRLIST_OK);
    if (list.count > 0) {
        CHECK(strcmp(list.paths[0], DIR "/B.PNG") == 0);
    }
    pathlist_free(&list);
    cleanup();
}

static void test_empty_dir(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    PathList list;
    CHECK_INT_EQ(dirlist_png(DIR, &list), DIRLIST_OK);
    CHECK_INT_EQ(list.count, 0);
    pathlist_free(&list);
    cleanup();
}

static void test_missing_and_not_a_dir(void) {
    cleanup();
    PathList list;
    CHECK_INT_EQ(dirlist_png("tmp_no_such_folder_here", &list), DIRLIST_NOT_FOUND);
    CHECK_INT_EQ(list.count, 0);

    CHECK_INT_EQ(fs_write_text("tmp_dirlist_file.png", "x"), 0);
    CHECK_INT_EQ(dirlist_png("tmp_dirlist_file.png", &list), DIRLIST_NOT_A_DIR);
    remove("tmp_dirlist_file.png");
}

static void test_cwd(void) {
    char buf[1024];
    CHECK_INT_EQ(dirlist_cwd(buf, sizeof(buf)), 0);
    CHECK(strlen(buf) > 0);
}

int main(void) {
    RUN(test_extension);
    RUN(test_lists_png_files_only);
    RUN(test_empty_dir);
    RUN(test_missing_and_not_a_dir);
    RUN(test_cwd);
    return TEST_EXIT();
}
