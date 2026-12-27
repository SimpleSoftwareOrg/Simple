#include "apps/factory/loop/clean/looptree.h"

#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/loop/read/looptext.h"
#include "ctest/ctest.h"

extern char *mkdtemp(char *form);
extern int32_t symlink(const char *target, const char *name);
extern char *realpath(const char *path, char *into);

enum { LOOPTREE_TEST_PATH = 4096, LOOPTREE_TEST_RUN = 20, LOOPTREE_TEST_BYTES = 10000, LOOPTREE_TEST_MANY = 500, LOOPTREE_TEST_ASKS = 200,
       LOOPTREE_TEST_PAUSE = 10 };

static looptree looptree_test_tree;
static uint32_t looptree_test_beats;
static char looptree_test_top[LOOPTREE_TEST_PATH];
static char looptree_test_name[LOOPTREE_TEST_PATH];
static char looptree_test_other[LOOPTREE_TEST_PATH];
static char looptree_test_bytes[LOOPTREE_TEST_BYTES];

static void looptree_test_beat(void *context) {
    uint32_t *beats = context;
    ++*beats;
}

static const char *looptree_test_path(const char *name) {
    (void)snprintf(looptree_test_name, sizeof looptree_test_name, "%.1000s/%.2000s", looptree_test_top, name);
    return looptree_test_name;
}

static bool looptree_test_folder(const char *name) {
    return mkdir(looptree_test_path(name), 0700) == 0;
}

static bool looptree_test_file(const char *name) {
    const int32_t file = open(looptree_test_path(name), O_WRONLY | O_CREAT | O_EXCL, 0600);
    const bool good = file >= 0 && write(file, looptree_test_bytes, sizeof looptree_test_bytes) == LOOPTREE_TEST_BYTES;
    if (file >= 0) (void)close(file);
    return good;
}

static bool looptree_test_there(const char *name) {
    return access(looptree_test_path(name), F_OK) == 0;
}

static bool looptree_test_link(const char *target, const char *name) {
    (void)snprintf(looptree_test_other, sizeof looptree_test_other, "%.1000s/%.200s", looptree_test_top, target);
    return symlink(looptree_test_other, looptree_test_path(name)) == 0;
}

static bool looptree_test_open(void) {
    const char *top = getenv("TMPDIR");
    (void)snprintf(looptree_test_name, sizeof looptree_test_name, "%s/looptree.XXXXXX", top != NULL ? top : "/tmp");
    return mkdtemp(looptree_test_name) != NULL && realpath(looptree_test_name, looptree_test_top) != NULL && looptree_test_folder("20")
           && looptree_test_folder("away") && looptree_test_file("away/kept");
}

static loopworld_output looptree_test_output(void) {
    return (loopworld_output){core_str_from_cstr(looptree_test_top), LOOPTREE_TEST_RUN, looptree_test_beat, &looptree_test_beats};
}

static loopworld_tree looptree_test_look(void) {
    const loopworld_output output = looptree_test_output();
    return looptree_look(&looptree_test_tree, &output);
}

static loopworld_tree looptree_test_clear(uint64_t *bytes) {
    const loopworld_output output = looptree_test_output();
    return looptree_clear(&looptree_test_tree, &output, bytes);
}

static bool looptree_test_fill(void) {
    return looptree_test_folder("20/.git") && looptree_test_folder("20/buck-out") && looptree_test_folder("20/buck-out/shut")
           && looptree_test_folder("20/buck-out/dark") && looptree_test_file("20/buck-out/shut/file")
           && looptree_test_link("away", "20/buck-out/shut/link") && chmod(looptree_test_path("20/buck-out/shut"), 0500) == 0
           && chmod(looptree_test_path("20/buck-out/dark"), 0) == 0;
}

static void a_build_output_goes_and_all_beside_it_stays(ctest_t *test) {
    uint64_t bytes = 0;
    CHECK(test, looptree_test_open());
    CHECK_EQ_I64(test, looptree_test_look(), LOOPWORLD_NOTHING);
    CHECK(test, looptree_test_fill());
    CHECK_EQ_I64(test, looptree_test_look(), LOOPWORLD_PLAIN);
    CHECK_EQ_I64(test, looptree_test_clear(&bytes), LOOPWORLD_TAKEN);
    CHECK(test, bytes >= LOOPTREE_TEST_BYTES);
    CHECK(test, looptree_test_beats > 0);
    CHECK(test, !looptree_test_there("20/buck-out"));
    CHECK(test, looptree_test_there("20/.git"));
    CHECK(test, looptree_test_there("away/kept"));
}

static void a_link_is_never_followed(ctest_t *test) {
    uint64_t bytes = 0;
    CHECK(test, looptree_test_open());
    CHECK_EQ_I64(test, symlink("../away", looptree_test_path("20/buck-out")), 0);
    CHECK_EQ_I64(test, looptree_test_look(), LOOPWORLD_REFUSED);
    CHECK_EQ_I64(test, looptree_test_clear(&bytes), LOOPWORLD_BROKEN);
    CHECK(test, looptree_test_there("away/kept"));
}

static void a_run_that_is_a_link_is_refused(ctest_t *test) {
    uint64_t bytes = 0;
    CHECK(test, looptree_test_open());
    CHECK_EQ_I64(test, rmdir(looptree_test_path("20")), 0);
    CHECK(test, looptree_test_folder("away/buck-out"));
    CHECK_EQ_I64(test, symlink("away", looptree_test_path("20")), 0);
    CHECK_EQ_I64(test, looptree_test_look(), LOOPWORLD_REFUSED);
    CHECK_EQ_I64(test, looptree_test_clear(&bytes), LOOPWORLD_REFUSED);
    CHECK(test, looptree_test_there("away/buck-out"));
}

static void a_file_of_that_name_is_refused(ctest_t *test) {
    CHECK(test, looptree_test_open());
    CHECK(test, looptree_test_file("20/buck-out"));
    CHECK_EQ_I64(test, looptree_test_look(), LOOPWORLD_REFUSED);
    CHECK(test, looptree_test_there("20/buck-out"));
}

static void only_the_last_name_of_a_file_frees_its_bytes(ctest_t *test) {
    struct stat facts;
    uint64_t bytes = 0;
    CHECK(test, looptree_test_open());
    CHECK(test, looptree_test_folder("20/buck-out"));
    CHECK(test, looptree_test_file("20/buck-out/one"));
    CHECK_EQ_I64(test, stat(looptree_test_path("20/buck-out/one"), &facts), 0);
    (void)snprintf(looptree_test_other, sizeof looptree_test_other, "%.1000s/20/buck-out/two", looptree_test_top);
    CHECK_EQ_I64(test, link(looptree_test_path("20/buck-out/one"), looptree_test_other), 0);
    (void)snprintf(looptree_test_other, sizeof looptree_test_other, "%.1000s/20/buck-out/kept", looptree_test_top);
    CHECK_EQ_I64(test, link(looptree_test_path("away/kept"), looptree_test_other), 0);
    CHECK_EQ_I64(test, looptree_test_clear(&bytes), LOOPWORLD_TAKEN);
    CHECK_EQ_U64(test, bytes, (uint64_t)facts.st_blocks * 512u);
    CHECK(test, looptree_test_there("away/kept"));
}

static bool looptree_test_into(const char *name) {
    return mkdir(name, 0700) == 0 && chdir(name) == 0;
}

static bool looptree_test_make_sides(void) {
    static const char *const sides[] = {"one", "two", "three"};
    bool good = true;
    for (size_t index = 0; good && index < sizeof sides / sizeof sides[0]; index++) {
        good = looptree_test_into(sides[index]) && mkdir("under", 0500) == 0 && chdir("..") == 0;
    }
    return good;
}

static bool looptree_test_make_deep(uint32_t deep) {
    bool good = looptree_test_folder("20/buck-out") && chdir(looptree_test_path("20/buck-out")) == 0;
    for (uint32_t index = 0; good && index < deep; index++) good = looptree_test_into("lifted-1");
    return good && looptree_test_make_sides() && chdir("/") == 0;
}

static void a_tree_of_any_depth_goes(ctest_t *test) {
    static const uint32_t deeps[] = {1, LOOPTREE_DEEP - 2, LOOPTREE_DEEP - 1, LOOPTREE_DEEP, LOOPTREE_DEEP + 1, 3 * LOOPTREE_DEEP, 5 * LOOPTREE_DEEP};
    uint64_t bytes = 0;
    CHECK(test, looptree_test_open());
    for (size_t index = 0; index < sizeof deeps / sizeof deeps[0]; index++) {
        CHECK(test, looptree_test_make_deep(deeps[index]));
        CHECK_EQ_I64(test, looptree_test_clear(&bytes), LOOPWORLD_TAKEN);
        CHECK(test, !looptree_test_there("20/buck-out"));
        CHECK_EQ_U64(test, looptree_test_tree.deep, 0);
    }
    CHECK(test, looptree_test_there("away/kept"));
}

static void a_folder_with_many_files_goes_whole(ctest_t *test) {
    char name[64];
    uint64_t bytes = 0;
    CHECK(test, looptree_test_open());
    CHECK(test, looptree_test_folder("20/buck-out"));
    for (uint32_t index = 0; index < LOOPTREE_TEST_MANY; index++) {
        (void)snprintf(name, sizeof name, "20/buck-out/a-rather-long-name-%u", index);
        CHECK(test, looptree_test_file(name));
    }
    CHECK_EQ_I64(test, looptree_test_clear(&bytes), LOOPWORLD_TAKEN);
    CHECK(test, !looptree_test_there("20/buck-out"));
}

static bool looptree_test_is_shut(const char *folder) {
    for (uint32_t ask = 0; ask < LOOPTREE_TEST_ASKS; ask++) {
        if (!looptree_opened(core_str_from_cstr(folder))) return true;
        (void)poll(NULL, 0, LOOPTREE_TEST_PAUSE);
    }
    return false;
}

static void an_open_file_is_seen(ctest_t *test) {
    static char folder[LOOPTREE_TEST_PATH];
    int32_t file;
    CHECK(test, looptree_test_open());
    CHECK(test, looptree_test_folder("20/buck-out"));
    CHECK(test, looptree_test_file("20/buck-out/one"));
    (void)snprintf(folder, sizeof folder, "%s", looptree_test_path("20/buck-out"));
    CHECK(test, looptree_test_is_shut(folder));
    file = open(looptree_test_path("20/buck-out/one"), O_RDONLY);
    CHECK(test, file >= 0);
    CHECK(test, looptree_opened(core_str_from_cstr(folder)));
    (void)close(file);
    CHECK(test, looptree_test_is_shut(folder));
    CHECK_EQ_I64(test, chdir(folder), 0);
    CHECK(test, looptree_opened(core_str_from_cstr(folder)));
}

CTEST_SUITE("looptree", {"a_build_output_goes_and_all_beside_it_stays", a_build_output_goes_and_all_beside_it_stays},
            {"a_link_is_never_followed", a_link_is_never_followed},
            {"a_run_that_is_a_link_is_refused", a_run_that_is_a_link_is_refused}, {"a_file_of_that_name_is_refused", a_file_of_that_name_is_refused},
            {"only_the_last_name_of_a_file_frees_its_bytes", only_the_last_name_of_a_file_frees_its_bytes},
            {"a_tree_of_any_depth_goes", a_tree_of_any_depth_goes},
            {"a_folder_with_many_files_goes_whole", a_folder_with_many_files_goes_whole}, {"an_open_file_is_seen", an_open_file_is_seen})
