#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/shtext/tests/shtext_kit.h"

enum { WHOLE = 1 << 20 };

static shtext_kit_said g_said;

static void check_counts(ctest_t *test, size_t index, shtext_counts expected) {
    CHECK_EQ_U64(test, g_said.counts[index].replaced, expected.replaced);
    CHECK_EQ_U64(test, g_said.counts[index].deleted, expected.deleted);
    CHECK_EQ_U64(test, g_said.counts[index].added, expected.added);
}

static void run_sed(ctest_t *test, const char *words) {
    shtext_kit_asked asked = {words, {NULL, 0}, WHOLE, SHTEXT_KIT_ROOM};
    CHECK(test, shtext_kit_open());
    shtext_kit_run(&asked, &g_said);
    CHECK(test, !g_said.over);
}

static void t_a_deletion_is_counted_as_a_change(ctest_t *test) {
    run_sed(test, "sed\037-i\037/int/d\037code.c");
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.files, 1);
    check_counts(test, 0, (shtext_counts){0, 2, 0});
    CHECK_EQ_STR(test, g_said.errors, "sed: code.c: 2 lines changed (0 replaced, 2 deleted, 0 added)\n");
}

static void t_each_kind_of_change_is_counted(ctest_t *test) {
    run_sed(test, "sed\037-i\0371i x\037abc");
    check_counts(test, 0, (shtext_counts){0, 0, 1});
    run_sed(test, "sed\037-i\037p\037abc");
    check_counts(test, 0, (shtext_counts){0, 0, 3});
    run_sed(test, "sed\037-i\0371,2c C\037abc");
    check_counts(test, 0, (shtext_counts){1, 1, 0});
    run_sed(test, "sed\037-i\037s/b/x\\ny/\037abc");
    check_counts(test, 0, (shtext_counts){1, 0, 1});
    run_sed(test, "sed\037-i\037-n\0372p\037abc");
    check_counts(test, 0, (shtext_counts){0, 2, 0});
    run_sed(test, "sed\037-i\037s/q/x/\037abc");
    check_counts(test, 0, (shtext_counts){0, 0, 0});
    CHECK_EQ_STR(test, g_said.errors, "sed: abc: 0 lines changed (0 replaced, 0 deleted, 0 added)\n");
}

static void t_q_adds_the_missing_line_feed(ctest_t *test) {
    run_sed(test, "sed\037-i\037$q\037no_end");
    CHECK_EQ_U64(test, g_said.files, 1);
    check_counts(test, 0, (shtext_counts){1, 0, 0});
    CHECK_EQ_STR(test, g_said.errors, "sed: no_end: 1 line changed (1 replaced, 0 deleted, 0 added)\n");
    run_sed(test, "sed\037-i\037p;$q\037no_end");
    CHECK_EQ_U64(test, g_said.files, 1);
    check_counts(test, 0, (shtext_counts){1, 0, 2});
    CHECK_EQ_STR(test, g_said.errors, "sed: no_end: 3 lines changed (1 replaced, 0 deleted, 2 added)\n");
}

static void t_what_q_cuts_off_is_deleted(ctest_t *test) {
    run_sed(test, "sed\037-i\0372q\037ten\037lib/one.txt");
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.files, 1);
    check_counts(test, 0, (shtext_counts){0, 8, 0});
    CHECK_EQ_STR(test, g_said.errors, "sed: ten: 8 lines changed (0 replaced, 8 deleted, 0 added)\n");
}

static void t_files_come_one_after_the_other(ctest_t *test) {
    run_sed(test, "sed\037-i\037s/red/RED/\037lib/one.txt\037lib/two.txt");
    CHECK_EQ_U64(test, g_said.files, 2);
    check_counts(test, 0, (shtext_counts){1, 0, 0});
    check_counts(test, 1, (shtext_counts){1, 0, 0});
    CHECK_EQ_STR(
        test,
        g_said.errors,
        "sed: lib/one.txt: 1 line changed (1 replaced, 0 deleted, 0 added)\n"
        "sed: lib/two.txt: 1 line changed (1 replaced, 0 deleted, 0 added)\n"
    );
    run_sed(test, "sed\037-i\0371d\037lib/one.txt\037empty\037no_end");
    CHECK_EQ_U64(test, g_said.files, 3);
    check_counts(test, 0, (shtext_counts){0, 1, 0});
    check_counts(test, 1, (shtext_counts){0, 0, 0});
    check_counts(test, 2, (shtext_counts){0, 1, 0});
    CHECK_EQ_STR(
        test,
        g_said.errors,
        "sed: lib/one.txt: 1 line changed (0 replaced, 1 deleted, 0 added)\n"
        "sed: empty: 0 lines changed (0 replaced, 0 deleted, 0 added)\n"
        "sed: no_end: 1 line changed (0 replaced, 1 deleted, 0 added)\n"
    );
}

static void t_a_range_does_not_go_on_in_the_next_file(ctest_t *test) {
    run_sed(test, "sed\037-i\037/b/,/x/d\037abc\037ten");
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.files, 2);
    check_counts(test, 0, (shtext_counts){0, 2, 0});
    check_counts(test, 1, (shtext_counts){0, 0, 0});
}

static void t_a_late_refusal_takes_all_back(ctest_t *test) {
    run_sed(test, "sed\037-i\037s/e/x/;s/\\w/y/\037abc\037words");
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
    CHECK_EQ_U64(test, g_said.files, 1);
}

CTEST_SUITE(
    "shtext_change",
    {"a_deletion_is_counted_as_a_change", t_a_deletion_is_counted_as_a_change},
    {"each_kind_of_change_is_counted", t_each_kind_of_change_is_counted},
    {"q_adds_the_missing_line_feed", t_q_adds_the_missing_line_feed},
    {"what_q_cuts_off_is_deleted", t_what_q_cuts_off_is_deleted},
    {"files_come_one_after_the_other", t_files_come_one_after_the_other},
    {"a_range_does_not_go_on_in_the_next_file", t_a_range_does_not_go_on_in_the_next_file},
    {"a_late_refusal_takes_all_back", t_a_late_refusal_takes_all_back}
)
