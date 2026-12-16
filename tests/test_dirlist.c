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
    remove(DIR "/f.avif");
    remove(DIR "/G.AVIF");
    remove(DIR "/h.AvIf");
    remove(DIR "/i.avif.bak");
    remove(DIR "/j.avi");
    remove(DIR "/k.webp");
    remove(DIR "/avif");
    remove(DIR "/sub.png/inner.png");
    fs_rmdir(DIR "/sub.png");
    fs_rmdir(DIR);
}

static void test_extension(void) {
    CHECK(dirlist_has_image_extension("a.png"));
    CHECK(dirlist_has_image_extension("a.PNG"));
    CHECK(dirlist_has_image_extension("a.pNg"));
    CHECK(dirlist_has_image_extension(".png"));
    CHECK(!dirlist_has_image_extension("png"));
    CHECK(!dirlist_has_image_extension("a.png.bak"));
    CHECK(!dirlist_has_image_extension("a.jpg"));
    CHECK(!dirlist_has_image_extension("a_png"));
    CHECK(!dirlist_has_image_extension(""));

    CHECK(dirlist_has_image_extension("a.avif"));
    CHECK(dirlist_has_image_extension("a.AVIF"));
    CHECK(dirlist_has_image_extension("a.AvIf"));
    CHECK(dirlist_has_image_extension(".avif"));
    CHECK(!dirlist_has_image_extension("avif"));
    CHECK(!dirlist_has_image_extension("a.avif.bak"));
    CHECK(!dirlist_has_image_extension("a.avi"));
    CHECK(!dirlist_has_image_extension("a.webp"));
    CHECK(!dirlist_has_image_extension("a.gif"));
    CHECK(!dirlist_has_image_extension("a_avif"));

    CHECK(dirlist_has_avif_extension("a.AVIF"));
    CHECK(!dirlist_has_avif_extension("a.png"));
    CHECK(!dirlist_has_avif_extension("vif"));
}

static void test_lists_image_files_only(void) {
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
    CHECK_INT_EQ(fs_write_text(DIR "/f.avif", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/G.AVIF", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/h.AvIf", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/i.avif.bak", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/j.avi", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/k.webp", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/avif", "x"), 0);

    PathList list;
    CHECK_INT_EQ(dirlist_images(DIR, &list), DIRLIST_OK);
    CHECK_INT_EQ(list.count, 6);
    if (list.count == 6) {
        /* PNG and AVIF in one list, sorted by byte order: uppercase first. */
        CHECK(strcmp(list.paths[0], DIR "/B.PNG") == 0);
        CHECK(strcmp(list.paths[1], DIR "/G.AVIF") == 0);
        CHECK(strcmp(list.paths[2], DIR "/a.png") == 0);
        CHECK(strcmp(list.paths[3], DIR "/c.Png") == 0);
        CHECK(strcmp(list.paths[4], DIR "/f.avif") == 0);
        CHECK(strcmp(list.paths[5], DIR "/h.AvIf") == 0);
    }
    pathlist_free(&list);

    /* A trailing separator does not double up. */
    CHECK_INT_EQ(dirlist_images(DIR "/", &list), DIRLIST_OK);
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
    CHECK_INT_EQ(dirlist_images(DIR, &list), DIRLIST_OK);
    CHECK_INT_EQ(list.count, 0);
    pathlist_free(&list);
    cleanup();
}

static void test_missing_and_not_a_dir(void) {
    cleanup();
    PathList list;
    CHECK_INT_EQ(dirlist_images("tmp_no_such_folder_here", &list), DIRLIST_NOT_FOUND);
    CHECK_INT_EQ(list.count, 0);

    CHECK_INT_EQ(fs_write_text("tmp_dirlist_file.png", "x"), 0);
    CHECK_INT_EQ(dirlist_images("tmp_dirlist_file.png", &list), DIRLIST_NOT_A_DIR);
    remove("tmp_dirlist_file.png");
}

static void test_read_file(void) {
    const unsigned char bytes[] = {0x00, 0x01, 0xff, 0x0a, 0x0d, 0x1a};
    CHECK_INT_EQ(fs_write("tmp_dirlist_read.bin", bytes, sizeof(bytes)), 0);
    unsigned char *data = NULL;
    size_t len = 0;
    CHECK_INT_EQ(dirlist_read_file("tmp_dirlist_read.bin", &data, &len), 0);
    CHECK_INT_EQ(len, sizeof(bytes));
    CHECK(data != NULL && memcmp(data, bytes, sizeof(bytes)) == 0);
    free(data);
    remove("tmp_dirlist_read.bin");
    CHECK_INT_EQ(dirlist_read_file("tmp_no_such_file.bin", &data, &len), -1);
    CHECK(data == NULL);
}

static void test_cwd(void) {
    char buf[1024];
    CHECK_INT_EQ(dirlist_cwd(buf, sizeof(buf)), 0);
    CHECK(strlen(buf) > 0);
}

int main(void) {
    RUN(test_extension);
    RUN(test_lists_image_files_only);
    RUN(test_empty_dir);
    RUN(test_missing_and_not_a_dir);
    RUN(test_read_file);
    RUN(test_cwd);
    return TEST_EXIT();
}
