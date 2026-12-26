#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/shgit/tests/shgit_kit.h"

enum { WHOLE = 1 << 20 };

static shgit_kit_said g_said;

static const char g_short[] =
    "M  a.txt\n"
    "M  bytes\n"
    "D  empty\n"
    "D  gone/deep/one.c\n"
    "D  gone/two.c\n"
    "M  lib-a/one.c\n"
    "M  lib.c\n"
    "M  lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\n"
    "A  lib/new.c\n"
    "M  lib/one.c\n"
    "M  name with space\n"
    "A  new_bytes\n"
    "A  new_empty\n"
    "A  new_tool\n"
    "M  no_end\n"
    "M  rows\n"
    "M  run.sh\n"
    "A  \"tab\\there\"\n"
    "M  w/big\n"
    "M  w/both\n"
    "M  w/little\n"
    "T  way\n"
    "M  \320\266.txt\n";

static void t_status_short_lists_every_change(ctest_t *test) {
    static const char *const cases[] = {"git|status|-s", "git|status|--short", "git|status|--porcelain"};
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        shgit_kit_run(cases[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
        CHECK_EQ_U64(test, g_said.exit_code, 0);
        CHECK_EQ_U64(test, g_said.change_count, 0);
        CHECK_EQ_STR(test, g_said.output, g_short);
        CHECK_EQ_STR(test, g_said.errors, "");
    }
}

static void t_status_names_the_way_to_land(ctest_t *test) {
    static const char want[] =
        "workspace 4 on version 12\n"
        "Changes against the version (git add is not needed):\n"
        "\tdeleted:    empty\n"
        "\tnew file:   lib/new.c\n"
        "\tmodified:   lib/one.c\n"
        "\ttypechange: way\n"
        "\n"
        "To land them: ws done MESSAGE\n";
    CHECK(test, shgit_kit_open());
    shgit_kit_run("git|status|lib/new.c|way|empty|lib/one.c", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.output, want);
    CHECK_EQ_STR(test, g_said.errors, "");
}

static void t_a_clean_workspace(ctest_t *test) {
    CHECK(test, shgit_kit_open());
    shgit_kit_run("git|status|same", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.output, "workspace 4 on version 12\nnothing to commit, working tree clean\n");
    CHECK_EQ_STR(test, g_said.errors, "");
    shgit_kit_run("git|status|-s|same", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, "");
    CHECK_EQ_STR(test, g_said.errors, "");
}

CTEST_SUITE("shgit_status", {"status_short_lists_every_change", t_status_short_lists_every_change},
            {"status_names_the_way_to_land", t_status_names_the_way_to_land}, {"a_clean_workspace", t_a_clean_workspace})
