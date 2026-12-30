#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxargs/tests/boxargskit.h"

#define WALLS \
    "bwrap\n--unshare-user\n--unshare-pid\n--unshare-ipc\n--unshare-uts\n--unshare-net\n--uid\n1000\n--gid\n1000\n" \
    "--hostname\nbox\n--cap-drop\nALL\n--new-session\n--die-with-parent\n--clearenv\n--proc\n/proc\n"

static const char script_lines[] = WALLS
    "--ro-bind\n/srv/work/7/history\n/history\n"
    "--size\n268435456\n--tmpfs\n/tmp\n"
    "--bind\n/srv/work/7/tree\n/tree\n"
    "--ro-bind\n/usr\n/usr\n"
    "--setenv\nHOME\n/tmp\n--setenv\nPATH\n/usr/bin\n"
    "--remount-ro\n/\n--chdir\n/tree/lib\n--\n/usr/bin/sh\n-c\nls --share-net\n";

static const char step_lines[] = WALLS
    "--ro-bind\n/srv/in/12\n/step\n"
    "--ro-bind\n/srv/tools/clang\n/step-tools\n"
    "--ro-bind\n/srv/tools/headers\n/step/include\n"
    "--bind\n/srv/out/12\n/step/out\n"
    "--size\n1048576\n--tmpfs\n/step/out/scratch\n"
    "--setenv\nEMPTY\n\n--setenv\nNOTE\n--share-net\n--setenv\nSOURCE_DATE_EPOCH\n0\n"
    "--remount-ro\n/\n--chdir\n/step\n--seccomp\n11\n--\n/step-tools/clang\n--version\n";

static const char bare_lines[] = WALLS "--ro-bind\n/srv/one/program\n/program\n--remount-ro\n/\n--chdir\n/\n--\n/program\n";

static char *const script_command[] = {"/usr/bin/sh", "-c", "ls --share-net", NULL};
static char *const step_command[] = {"/step-tools/clang", "--version", NULL};
static char *const bare_command[] = {"/program", NULL};
static const int32_t step_filter = 11;

static boxargs box;
static boxargs_list list;
static char text[BOXARGSKIT_TEXT];

static void t_the_list_of_a_script_is_exact(ctest_t *test) {
    boxargskit_script(&box);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, script_command, NULL), BOXARGS_FINE);
    CHECK_EQ_STR(test, boxargskit_lines(text, &list), script_lines);
}

static void t_the_list_of_a_build_step_is_exact(ctest_t *test) {
    boxargskit_step(&box);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, step_command, &step_filter), BOXARGS_FINE);
    CHECK_EQ_STR(test, boxargskit_lines(text, &list), step_lines);
}

static void t_the_list_of_a_bare_program_is_exact(ctest_t *test) {
    boxargskit_bare(&box);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, bare_command, NULL), BOXARGS_FINE);
    CHECK_EQ_STR(test, boxargskit_lines(text, &list), bare_lines);
}

static void t_the_order_of_the_record_does_not_matter(ctest_t *test) {
    boxargskit_step(&box);
    boxargskit_turn(&box);
    CHECK_EQ_STR(test, box.mounts[0].to, "/step/include");
    CHECK_EQ_U64(test, boxargs_make(&list, &box, step_command, &step_filter), BOXARGS_FINE);
    CHECK_EQ_STR(test, boxargskit_lines(text, &list), step_lines);
}

static void t_a_mount_outside_comes_before_one_inside(ctest_t *test) {
    size_t outside;
    size_t inside;
    boxargskit_step(&box);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, step_command, NULL), BOXARGS_FINE);
    outside = boxargskit_find(&list, "--ro-bind");
    inside = boxargskit_find(&list, "--bind");
    CHECK_EQ_STR(test, list.words[outside + 2u], "/step");
    CHECK_EQ_STR(test, list.words[inside + 2u], "/step/out");
    CHECK(test, outside < inside);
    CHECK(test, inside < boxargskit_find(&list, "--tmpfs"));
}

static void sealed(ctest_t *test, char *const *command, size_t wanted) {
    size_t mounts;
    CHECK_EQ_U64(test, boxargs_make(&list, &box, command, NULL), BOXARGS_FINE);
    CHECK(test, boxargskit_is_sealed(&list, &mounts));
    CHECK_EQ_U64(test, mounts, wanted);
    CHECK(test, boxargskit_find(&list, "--unshare-net") > 0u);
    CHECK_EQ_U64(test, boxargskit_find(&list, "--share-net"), 0);
}

static void t_there_is_no_way_to_ask_for_a_network(ctest_t *test) {
    static char *const asking[] = {"--share-net", "--share-net", NULL};
    boxargskit_script(&box);
    sealed(test, asking, 4);
    boxargskit_step(&box);
    sealed(test, asking, 5);
    boxargskit_bare(&box);
    sealed(test, asking, 1);
    box.pairs[0] = (boxargs_pair){"NETWORK", "--share-net"};
    box.pair_count = 1;
    box.mounts[0].from = "/--share-net";
    box.mounts[0].to = "/--share-net";
    box.work = "/--share-net";
    sealed(test, asking, 1);
    box.work = "--share-net";
    CHECK_EQ_U64(test, boxargs_make(&list, &box, asking, NULL), BOXARGS_NO_PATH);
    box.work = "/";
    box.pairs[0].name = "--share-net";
    CHECK_EQ_U64(test, boxargs_make(&list, &box, asking, NULL), BOXARGS_NO_NAME);
}

static void t_an_unknown_access_is_never_a_network(ctest_t *test) {
    static const uint32_t unknown[] = {0, BOXARGS_MEMORY + 1, 5, 255, UINT32_MAX};
    for (size_t place = 0; place < sizeof unknown / sizeof unknown[0]; place++) {
        boxargskit_bare(&box);
        box.mounts[0].access = unknown[place];
        CHECK_EQ_U64(test, boxargs_make(&list, &box, bare_command, NULL), BOXARGS_NO_ACCESS);
        CHECK_EQ_U64(test, list.count, 0);
    }
}

CTEST_SUITE("boxargs_list", {"the_list_of_a_script_is_exact", t_the_list_of_a_script_is_exact},
            {"the_list_of_a_build_step_is_exact", t_the_list_of_a_build_step_is_exact},
            {"the_list_of_a_bare_program_is_exact", t_the_list_of_a_bare_program_is_exact},
            {"the_order_of_the_record_does_not_matter", t_the_order_of_the_record_does_not_matter},
            {"a_mount_outside_comes_before_one_inside", t_a_mount_outside_comes_before_one_inside},
            {"there_is_no_way_to_ask_for_a_network", t_there_is_no_way_to_ask_for_a_network},
            {"an_unknown_access_is_never_a_network", t_an_unknown_access_is_never_a_network})
