#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/rootload/src/rootload_internal.h"

extern int symlink(const char *target, const char *path);

enum { FOLDER_KIND = 0040000, PATH_ROOM = 600, RUNS = 1000, DEPLOYS = 1001, STRANGER = 1002 };

typedef struct way_step {
    uint32_t user;
    uint32_t mode;
} way_step;

static char base[PATH_ROOM];

static const char *path_in(const char *name) {
    static char path[PATH_ROOM * 2];
    (void)snprintf(path, sizeof path, "%s/%s", base, name);
    return path;
}

static uint32_t taken_by(uint32_t user, const way_step *steps, uint32_t count) {
    rootload_way way = {.user = user};
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count; index++) {
        struct stat found = {.st_mode = FOLDER_KIND | steps[index].mode, .st_uid = steps[index].user};
        if (!rootload_way_takes(&way, &found, index + 1u == count)) return taken;
        taken++;
    }
    return taken;
}

static uint32_t taken_of(const way_step *steps, uint32_t count) {
    return taken_by(RUNS, steps, count);
}

static void t_every_folder_belongs_to_root_or_to_the_owner_of_the_last(ctest_t *test) {
    static const way_step all_root[] = {{0, 0755}, {0, 0755}, {0, 0700}};
    static const way_step deploy[] = {{0, 0755}, {DEPLOYS, 0755}, {0, 0755}, {DEPLOYS, 0755}};
    static const way_step stranger[] = {{0, 0755}, {STRANGER, 0755}, {DEPLOYS, 0755}};
    static const way_step stranger_above_root[] = {{0, 0755}, {STRANGER, 0755}, {0, 0755}};
    static const way_step program[] = {{0, 0755}, {RUNS, 0755}, {0, 0755}};
    CHECK_EQ_U64(test, taken_of(all_root, 3), 3);
    CHECK_EQ_U64(test, taken_of(deploy, 4), 4);
    CHECK_EQ_U64(test, taken_of(stranger, 3), 2);
    CHECK_EQ_U64(test, taken_of(stranger_above_root, 3), 2);
    CHECK_EQ_U64(test, taken_of(program, 3), 1);
}

static void t_a_program_of_root_takes_only_folders_of_root(ctest_t *test) {
    static const way_step all_root[] = {{0, 0755}, {0, 0755}, {0, 0700}};
    static const way_step deploy[] = {{0, 0755}, {DEPLOYS, 0755}, {DEPLOYS, 0755}};
    CHECK_EQ_U64(test, taken_by(0, all_root, 3), 3);
    CHECK_EQ_U64(test, taken_by(0, deploy, 3), 1);
}

static void t_a_folder_that_others_may_write_is_refused_also_a_sticky_one(ctest_t *test) {
    static const uint32_t modes[] = {0775, 0757, 0777, 01777};
    for (size_t index = 0; index < sizeof modes / sizeof modes[0]; index++) {
        const way_step steps[] = {{0, 0755}, {0, modes[index]}, {0, 0755}};
        CHECK_EQ_U64(test, taken_of(steps, 3), 1);
    }
}

static bool made(void) {
    const char *room = getenv("TMPDIR");
    (void)snprintf(base, sizeof base, "%s/way-%ld", room == NULL ? "." : room, (long)getpid());
    return mkdir(base, 0700) == 0 && mkdir(path_in("one"), 0755) == 0 && mkdir(path_in("one/two"), 0755) == 0 &&
           mkdir(path_in("one/two/three"), 0755) == 0 && symlink("one", path_in("link")) == 0;
}

static void gone(ctest_t *test) {
    CHECK(test, unlink(path_in("link")) == 0 && rmdir(path_in("one/two/three")) == 0);
    CHECK(test, rmdir(path_in("one/two")) == 0 && rmdir(path_in("one")) == 0 && rmdir(base) == 0);
}

static const char *walked(const char *path) {
    static char told[PATH_ROOM];
    rootload_way way = {.user = UINT32_MAX};
    int32_t found = rootload_walk(pdl_folder(base), core_str_from_cstr(path), &way);
    if (found >= 0) {
        rootload_shut(found);
        return "taken";
    }
    (void)snprintf(told, sizeof told, "%.*s", (int)way.judged, path);
    return told;
}

static void t_the_walk_judges_each_folder_on_the_way_and_says_where_it_ends(ctest_t *test) {
    CHECK(test, made());
    CHECK_EQ_STR(test, walked("/one/two/three"), "taken");
    CHECK_EQ_STR(test, walked("//one//two/three//"), "taken");
    CHECK(test, chmod(path_in("one"), 0775) == 0);
    CHECK_EQ_STR(test, walked("/one/two/three"), "/one");
    CHECK(test, chmod(path_in("one"), 0755) == 0 && chmod(path_in("one/two"), 01777) == 0);
    CHECK_EQ_STR(test, walked("/one/two/three"), "/one/two");
    CHECK(test, chmod(path_in("one/two"), 0755) == 0 && chmod(base, 0770) == 0);
    CHECK_EQ_STR(test, walked("/one/two/three"), "");
    CHECK(test, chmod(base, 0700) == 0);
    gone(test);
}

static void t_the_walk_takes_no_link_and_no_way_back(ctest_t *test) {
    CHECK(test, made());
    CHECK_EQ_STR(test, walked("/link/two/three"), "/link");
    CHECK_EQ_STR(test, walked("/link/"), "/link");
    CHECK_EQ_STR(test, walked("/one/../one/two"), "/one/..");
    CHECK_EQ_STR(test, walked("/one/none/three"), "/one/none");
    gone(test);
}

CTEST_SUITE("rootload_way",
            {"every_folder_belongs_to_root_or_to_the_owner_of_the_last", t_every_folder_belongs_to_root_or_to_the_owner_of_the_last},
            {"a_program_of_root_takes_only_folders_of_root", t_a_program_of_root_takes_only_folders_of_root},
            {"a_folder_that_others_may_write_is_refused_also_a_sticky_one", t_a_folder_that_others_may_write_is_refused_also_a_sticky_one},
            {"the_walk_judges_each_folder_on_the_way_and_says_where_it_ends",
             t_the_walk_judges_each_folder_on_the_way_and_says_where_it_ends},
            {"the_walk_takes_no_link_and_no_way_back", t_the_walk_takes_no_link_and_no_way_back})
