#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

static book_kit_record record;

static bool sound_after(ctest_t *test, const book_kit_change *change) {
    CHECK(test, book_kit_read(core_str_from_cstr(book_kit_good[change->line]), &record));
    CHECK(test, book_kit_is_valid(&record) && book_kit_is_sound(&record));
    CHECK(test, catalog_book_kit_apply(&record, change));
    return book_kit_is_sound(&record);
}

static void expect_all(ctest_t *test, const book_kit_change *changes, size_t count, bool want) {
    for (size_t index = 0; index < count; index++) {
        const char *said = changes[index].head != NULL ? changes[index].head : changes[index].row;
        CHECK_EQ_STR(test, sound_after(test, &changes[index]) == want ? "" : said, "");
    }
}

static bool line_is_sound(ctest_t *test, const char *line) {
    CHECK(test, book_kit_read(core_str_from_cstr(line), &record));
    CHECK(test, book_kit_is_valid(&record));
    return book_kit_is_sound(&record);
}

static void t_every_good_line_is_valid_and_sound(ctest_t *test) {
    for (size_t index = 0; index < BOOK_KIT_GOOD; index++) {
        CHECK_EQ_STR(test, line_is_sound(test, book_kit_good[index]) ? "" : book_kit_good[index], "");
    }
}

static void t_the_number_0_is_no_check(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_TEST, "check=0", NULL}, {BOOK_KIT_FIGURES, NULL, "check=0"}, {BOOK_KIT_SLIP, "check=0", NULL}, {BOOK_KIT_QUIET, "check=0", NULL},
        {BOOK_KIT_LISTED, "check=0", NULL}, {BOOK_KIT_UNSTEADY, "check=0", NULL}, {BOOK_KIT_LOST, NULL, "check=0"}, {BOOK_KIT_LOOK, NULL, "check=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    CHECK(test, !line_is_sound(test, "1 gone handed=1 project=1 rows=2 | check=7, check=0"));
    CHECK(test, line_is_sound(test, "1 gone handed=1 project=1 rows=2 | check=7, check=6"));
    CHECK(test, !line_is_sound(test, "1 looked list=1 day=1 looked=2 held=2 rule=1 | check=7 corner=1, check=0 corner=1"));
}

static void t_a_yes_stands_only_with_its_form(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_TEST, "yes=0", NULL}, {BOOK_KIT_TEST, "yes_form=0", NULL}, {BOOK_KIT_TRIAL, "yes=n:c1", NULL}, {BOOK_KIT_TRIAL, "yes_form=1", NULL},
        {BOOK_KIT_LOST, "yes=0", NULL}, {BOOK_KIT_LOST, "yes_form=0", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_TEST, "yes=0 yes_form=0", NULL}, {BOOK_KIT_LOST, "yes=0 yes_form=0", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_removed_needs_a_yes_and_a_proof_and_nothing_else_has_a_proof(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_GOES, "proof=0", NULL}, {BOOK_KIT_GOES, "yes=0 yes_form=0", NULL}, {BOOK_KIT_GOES, "state=2", NULL},
        {BOOK_KIT_GOES, "state=1", NULL}, {BOOK_KIT_TEST, "proof=d:P1", NULL}, {BOOK_KIT_TEST, "state=3", NULL},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_GOES, "state=2 proof=0", NULL}, {BOOK_KIT_TEST, "version=0 group=0 kind=0", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_the_ends_of_reds_are_not_more_than_the_reds(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_FIGURES, NULL, "reds=9"}, {BOOK_KIT_FIGURES, NULL, "catches=5"}, {BOOK_KIT_FIGURES, NULL, "false_alarms=4"},
        {BOOK_KIT_FIGURES, NULL, "unsteady=3"}, {BOOK_KIT_FIGURES, NULL, "given_up=2"}, {BOOK_KIT_FIGURES, NULL, "catches=4294967295"},
    };
    static const book_kit_change taken[] = {{BOOK_KIT_FIGURES, NULL, "reds=41"}, {BOOK_KIT_FIGURES, NULL, "given_up=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_time_stands_only_with_the_count_of_its_runs(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_FIGURES, NULL, "cpu_ms=0"}, {BOOK_KIT_FIGURES, NULL, "cpu_timed=0"}, {BOOK_KIT_FIGURES, NULL, "cpu_timed=41"},
        {BOOK_KIT_FIGURES, NULL, "cpu_ms=29"}, {BOOK_KIT_FIGURES, NULL, "wait_ms=0"}, {BOOK_KIT_FIGURES, NULL, "wait_timed=0"},
        {BOOK_KIT_FIGURES, NULL, "wait_timed=41"}, {BOOK_KIT_FIGURES, NULL, "wait_ms=39"},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_FIGURES, NULL, "cpu_ms=30"}, {BOOK_KIT_FIGURES, NULL, "cpu_ms=0 cpu_timed=0"}, {BOOK_KIT_FIGURES, NULL, "wait_ms=0 wait_timed=0"},
        {BOOK_KIT_FIGURES, NULL, "wait_ms=40"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_first_and_a_last_day_belong_to_runs(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_FIGURES, NULL, "began=0"}, {BOOK_KIT_FIGURES, NULL, "last=0"}, {BOOK_KIT_FIGURES, NULL, "last=20810"},
        {BOOK_KIT_FIGURES, NULL, "runs=0 cpu_ms=0 cpu_timed=0 wait_ms=0 wait_timed=0"},
        {BOOK_KIT_FIGURES, NULL, "runs=0 cpu_ms=0 cpu_timed=0 wait_ms=0 wait_timed=0 last=0"},
        {BOOK_KIT_FIGURES, NULL, "runs=0 cpu_ms=0 cpu_timed=0 wait_ms=0 wait_timed=0 began=0"},
        {BOOK_KIT_FIGURES, "first_day=20851", NULL}, {BOOK_KIT_FIGURES, "part=2", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_FIGURES, NULL, "began=20850"}, {BOOK_KIT_FIGURES, NULL, "began=5 last=5"}, {BOOK_KIT_FIGURES, "first_day=20850", NULL},
        {BOOK_KIT_FIGURES, "part=2 parts=2", NULL},
        {BOOK_KIT_FIGURES, NULL, "runs=0 cpu_ms=0 cpu_timed=0 wait_ms=0 wait_timed=0 began=0 last=0 not_run=12"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_late_file_or_a_clock_that_was_ahead_refuses_no_figures(ctest_t *test) {
    static const book_kit_change taken[] = {
        {BOOK_KIT_FIGURES, "first_day=20848 last_day=20848", NULL}, {BOOK_KIT_FIGURES, NULL, "last=20851"}, {BOOK_KIT_FIGURES, NULL, "last=21265"},
        {BOOK_KIT_FIGURES, NULL, "began=21265 last=21265"},
    };
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_the_rows_stand_by_number_corner_and_version(ctest_t *test) {
    static const char *const taken[] = {
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=255 corner=9 version=n:b, check=256 corner=1",
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=5 corner=1 version=n:b, check=5 corner=2",
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=5 corner=1, check=5 corner=1 version=n:b",
    };
    static const char *const refused[] = {
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=256 corner=1, check=255 corner=9 version=n:b",
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=5 corner=2, check=5 corner=1 version=n:b",
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=5 corner=1 version=n:b, check=5 corner=1",
        "1 counted handed=1 project=1 series=1 first_day=1 last_day=1 rows=2 part=1 parts=1 | check=5 corner=1 version=n:b, check=5 corner=1 version=n:b",
    };
    for (size_t index = 0; index < sizeof taken / sizeof taken[0]; index++) CHECK(test, line_is_sound(test, taken[index]));
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) CHECK(test, !line_is_sound(test, refused[index]));
}

static void t_rows_of_another_length_are_refused(ctest_t *test) {
    static const unsigned char room[2 * BOOK_COUNTED_ROW_BYTES] = {1};
    book_counted counted = {.handed = 1, .project = 1, .series = 1, .first_day = 1, .last_day = 1, .part = 1, .parts = 1};
    book_gone gone = {.handed = 1, .project = 1};
    CHECK(test, !book_counted_sound(&counted, (ev_bytes){.bytes = room, .len = 0}));
    CHECK(test, !book_gone_sound(&gone, (ev_bytes){.bytes = room, .len = 0}));
    gone.rows = 1;
    CHECK(test, book_gone_sound(&gone, (ev_bytes){.bytes = room, .len = BOOK_GONE_ROW_BYTES}));
    CHECK(test, !book_gone_sound(&gone, (ev_bytes){.bytes = room, .len = 0}));
    CHECK(test, !book_gone_sound(&gone, (ev_bytes){.bytes = room, .len = 2 * BOOK_GONE_ROW_BYTES}));
}

static void t_a_text_of_another_length_is_refused(ctest_t *test) {
    static const unsigned char room[] = {'a', 'b', 'c'};
    book_known known = {.check = 1, .project = 1, .state = BOOK_ALWAYS, .name_bytes = 2};
    book_corner corner = {.project = 1, .corner = 2, .path_bytes = 2};
    for (uint32_t length = 0; length <= sizeof room; length++) {
        ev_bytes text = {.bytes = room, .len = length};
        CHECK_EQ_I64(test, book_known_sound(&known, text), length == 2);
        CHECK_EQ_I64(test, book_corner_sound(&corner, text), length == 2);
    }
    known.name_bytes = 0;
    corner.path_bytes = 0;
    CHECK(test, !book_known_sound(&known, (ev_bytes){.bytes = room, .len = 0}));
    CHECK(test, !book_corner_sound(&corner, (ev_bytes){.bytes = room, .len = 0}));
}

static void t_a_count_of_rows_that_does_not_fit_is_refused(ctest_t *test) {
    book_counted counted;
    CHECK(test, book_kit_read(core_str_from_cstr(book_kit_good[BOOK_KIT_FIGURES]), &record));
    memcpy(&counted, record.bytes, sizeof counted);
    ev_bytes rows = {.bytes = record.bytes + sizeof counted, .len = 2 * BOOK_COUNTED_ROW_BYTES};
    CHECK(test, book_counted_sound(&counted, rows));
    rows.len = BOOK_COUNTED_ROW_BYTES;
    CHECK(test, !book_counted_sound(&counted, rows));
    counted.rows = 1;
    CHECK(test, book_counted_sound(&counted, rows));
    rows.len = 2 * BOOK_COUNTED_ROW_BYTES;
    CHECK(test, !book_counted_sound(&counted, rows));
}

static void t_a_slip_names_the_red_tree(ctest_t *test) {
    static const book_kit_change refused[] = {
        {BOOK_KIT_SLIP, "tree=0", NULL}, {BOOK_KIT_SLIP_GIT, "tree=0", NULL}, {BOOK_KIT_SLIP_GIT, "tree=d:T2", NULL},
        {BOOK_KIT_SLIP, "tree_form=1", NULL},
    };
    static const book_kit_change taken[] = {
        {BOOK_KIT_SLIP, "tree_form=2", NULL}, {BOOK_KIT_SLIP, "version=0 day=0 corner=0 how=4", NULL}, {BOOK_KIT_SLIP_GIT, "tree_form=2", NULL},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_corner_1_is_the_whole_tree_and_no_other(ctest_t *test) {
    static const book_kit_change refused[] = {{BOOK_KIT_WHOLE, "corner=2", NULL}, {BOOK_KIT_FOLDER, "corner=1", NULL}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    CHECK(test, line_is_sound(test, "1 corner project=1 corner=2 path_bytes=1 | a"));
    CHECK(test, line_is_sound(test, "1 corner project=1 corner=2 path_bytes=2 | .a"));
}

CTEST_SUITE("book_read_checks",
            {"every_good_line_is_valid_and_sound", t_every_good_line_is_valid_and_sound},
            {"the_number_0_is_no_check", t_the_number_0_is_no_check},
            {"a_yes_stands_only_with_its_form", t_a_yes_stands_only_with_its_form},
            {"removed_needs_a_yes_and_a_proof_and_nothing_else_has_a_proof", t_removed_needs_a_yes_and_a_proof_and_nothing_else_has_a_proof},
            {"the_ends_of_reds_are_not_more_than_the_reds", t_the_ends_of_reds_are_not_more_than_the_reds},
            {"a_time_stands_only_with_the_count_of_its_runs", t_a_time_stands_only_with_the_count_of_its_runs},
            {"a_first_and_a_last_day_belong_to_runs", t_a_first_and_a_last_day_belong_to_runs},
            {"a_late_file_or_a_clock_that_was_ahead_refuses_no_figures", t_a_late_file_or_a_clock_that_was_ahead_refuses_no_figures},
            {"the_rows_stand_by_number_corner_and_version", t_the_rows_stand_by_number_corner_and_version},
            {"rows_of_another_length_are_refused", t_rows_of_another_length_are_refused},
            {"a_text_of_another_length_is_refused", t_a_text_of_another_length_is_refused},
            {"a_count_of_rows_that_does_not_fit_is_refused", t_a_count_of_rows_that_does_not_fit_is_refused},
            {"a_slip_names_the_red_tree", t_a_slip_names_the_red_tree},
            {"corner_1_is_the_whole_tree_and_no_other", t_corner_1_is_the_whole_tree_and_no_other})
