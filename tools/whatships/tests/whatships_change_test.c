#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/whatships/tests/whatships_kit.h"

enum { ONLY_LIMIT = 10715000 };

static const char demo[] = "app demo a\nroom 5424\nroom 10714784\npart - apps/demo/root:demo 1\npart kiosk lib/rt/evstep:evstep 2\n"
                           "part tally lib/rt/evstep:evstep 2\npart tally systems/demo_tally/counts/counter:counter 3\n";

static void t_a_comment_changes_no_program(ctest_t *test) {
    const char *after = "app demo a\nroom 5424\nroom 10714784\npart - apps/demo/root:demo 1\npart kiosk lib/rt/evstep:evstep 4\n"
                        "part tally lib/rt/evstep:evstep 4\npart tally systems/demo_tally/counts/counter:counter 3\n";
    CHECK_EQ_STR(test, whatships_kit_written(demo, after),
                 "app=demo program=same systems=-\nnothing will be restarted\n"
                 "ship 1 demo same - aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa "
                 "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa 1\n"
                 "folder demo lib/rt/evstep marks=none handlers=none\n");
}

static void t_a_changed_library_names_all_its_systems(ctest_t *test) {
    const char *after = "app demo b\nroom 5424\nroom 10714784\npart - apps/demo/root:demo 1\npart kiosk lib/rt/evstep:evstep 4\n"
                        "part tally lib/rt/evstep:evstep 4\npart tally systems/demo_tally/counts/counter:counter 3\n";
    CHECK_EQ_STR(test, whatships_kit_written(demo, after),
                 "app=demo program=changed systems=kiosk,tally\n"
                 "ship 1 demo changed kiosk,tally aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa "
                 "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 1\n"
                 "folder demo lib/rt/evstep marks=none handlers=none\n");
}

static void t_only_the_system_of_a_changed_folder_is_named(ctest_t *test) {
    const char *after = "app demo b\nroom 5424\npart - apps/demo/root:demo 1\npart kiosk lib/rt/evstep:evstep 2\n"
                        "part tally lib/rt/evstep:evstep 2\npart tally systems/demo_tally/counts/counter:counter 4\n";
    CHECK_EQ_STR(test, whatships_kit_written(demo, after),
                 "app=demo program=changed systems=tally\n"
                 "ship 1 demo changed tally aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa "
                 "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 1\n"
                 "folder demo systems/demo_tally/counts/counter marks=none handlers=changed\n");
}

static void t_a_header_that_only_its_users_see_names_its_folder(ctest_t *test) {
    const char *before = "app demo a\nroom 1\npart - lib/edge/access:access 1\npart - systems/demo_tally/counts/counter:counter 2\n"
                         "part - systems/demo_tally/counts/shown:shown 8\n"
                         "part kiosk lib/edge/access:access 3\npart tally systems/demo_tally/counts/counter:counter 4\n";
    const char *after = "app demo b\nroom 1\npart - lib/edge/access:access 5\npart - systems/demo_tally/counts/counter:counter 6\n"
                        "part - systems/demo_tally/counts/shown:shown 9\n"
                        "part kiosk lib/edge/access:access 3\npart tally systems/demo_tally/counts/counter:counter 7\n";
    CHECK_EQ_STR(test, whatships_kit_written(before, after),
                 "app=demo program=changed systems=tally\n"
                 "ship 1 demo changed tally aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa "
                 "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 3\n"
                 "folder demo lib/edge/access marks=sign-in,rights,outside handlers=none\n"
                 "folder demo systems/demo_tally/counts/counter marks=none handlers=changed\n"
                 "folder demo systems/demo_tally/counts/shown marks=none handlers=changed\n");
}

static void t_a_library_that_comes_or_goes_is_a_change(ctest_t *test) {
    const char *after = "app demo b\nroom 1\npart - apps/demo/root:demo 1\npart kiosk lib/rt/evstep:evstep 2\n"
                        "part tally lib/new/thing:thing 5\npart tally lib/rt/evstep:evstep 2\n";
    const whatships_change *change = whatships_kit_change(demo, after);
    CHECK(test, change != NULL);
    if (change == NULL) return;
    CHECK_EQ_U64(test, change->system_count, 1);
    CHECK_EQ_U64(test, change->folders_changed, 2);
    CHECK(test, core_str_eq(change->folders[0], core_str_from_cstr("lib/new/thing")));
    CHECK(test, core_str_eq(change->folders[1], core_str_from_cstr("systems/demo_tally/counts/counter")));
    CHECK(test, !change->marks[0].known);
}

static void t_a_new_and_a_gone_app_are_said(ctest_t *test) {
    CHECK_EQ_STR(test, whatships_kit_written("app demo a\nroom 1\n", "app edge b\nroom 1\n"),
                 "app=demo program=gone systems=-\n"
                 "ship 1 demo gone - aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa - 0\n"
                 "app=edge program=new systems=-\n"
                 "ship 1 edge new - - bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 0\n");
}

static void t_too_much_memory_is_an_error(ctest_t *test) {
    const whatships_change *change = whatships_kit_change("app demo a\nroom 5424\n", demo);
    char bytes[256];
    core_buf_t text;
    CHECK(test, change != NULL && core_buf_init(&text, bytes, sizeof bytes));
    if (change == NULL) return;
    CHECK_EQ_U64(test, whatships_too_much(change, ONLY_LIMIT), 5208);
    CHECK_EQ_U64(test, whatships_too_much(change, 10720208), 0);
    CHECK_EQ_U64(test, whatships_too_much(change, 10720207), 1);
    CHECK_EQ_U64(test, whatships_too_much(change, 0), 0);
    whatships_write_memory(change, ONLY_LIMIT, &text);
    CHECK_EQ_STR(test, bytes, "memory demo before=5424 after=10720208 limit=10715000 too_much=5208\n");
}

static void t_one_app_over_its_limit_is_an_error(ctest_t *test) {
    static const whatships_limit rows[] = {{"demo", ONLY_LIMIT}, {"edge", 7}};
    static const whatships_limit wide[] = {{"demo", 10720208}, {"edge", 7}};
    const whatships_limits limits = {.rows = rows, .count = 2};
    const whatships_limits fitting = {.rows = wide, .count = 2};
    const char *before = "app demo a\nroom 1\napp edge b\nroom 1\n";
    const char *after = "app demo c\nroom 5424\nroom 10714784\napp edge d\nroom 7\n";
    const char *words;
    CHECK_EQ_I64(test, whatships_kit_answer(before, after, &limits, &words), 5);
    CHECK_EQ_STR(test, words,
                 "app=demo program=changed systems=-\n"
                 "ship 1 demo changed - aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa "
                 "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc 0\n"
                 "memory demo before=1 after=10720208 limit=10715000 too_much=5208\n"
                 "app=edge program=changed systems=-\n"
                 "ship 1 edge changed - bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb "
                 "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd 0\n"
                 "memory edge before=1 after=7 limit=7 too_much=0\n");
    CHECK_EQ_I64(test, whatships_kit_answer(before, after, &fitting, &words), 0);
    CHECK_EQ_I64(test, whatships_kit_answer(before, after, NULL, &words), 0);
}

static void t_an_answer_that_does_not_fit_is_an_error(ctest_t *test) {
    static whatships_shot shot;
    static whatships_change change;
    whatships_walk walk = {.before = &shot, .after = &shot};
    char bytes[8];
    core_buf_t text;
    CHECK_EQ_U64(test, whatships_read(whatships_kit_text(0, "app demo a\nroom 1\n"), &shot), 0);
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK_EQ_I64(test, whatships_show(&walk, NULL, &change, &text), 6);
}

CTEST_SUITE("whatships_change",
            {"a_comment_changes_no_program", t_a_comment_changes_no_program},
            {"a_changed_library_names_all_its_systems", t_a_changed_library_names_all_its_systems},
            {"only_the_system_of_a_changed_folder_is_named", t_only_the_system_of_a_changed_folder_is_named},
            {"a_header_that_only_its_users_see_names_its_folder", t_a_header_that_only_its_users_see_names_its_folder},
            {"a_library_that_comes_or_goes_is_a_change", t_a_library_that_comes_or_goes_is_a_change},
            {"a_new_and_a_gone_app_are_said", t_a_new_and_a_gone_app_are_said},
            {"too_much_memory_is_an_error", t_too_much_memory_is_an_error},
            {"one_app_over_its_limit_is_an_error", t_one_app_over_its_limit_is_an_error},
            {"an_answer_that_does_not_fit_is_an_error", t_an_answer_that_does_not_fit_is_an_error})
