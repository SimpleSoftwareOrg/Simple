#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/nowtext/nowtext.h"
#include "lib/view/nowtext/tests/nowtext_kit.h"

enum { ROOM = 4100, FOLDERS = 3, WAITS = 5, AGES = 4 };

typedef struct silent_case {
    uint64_t age_ms;
    const char *text;
} silent_case;

static const core_str_t folders[FOLDERS] = {{"lib/a", 5}, {"lib/b/c", 7}, {"apps/one", 8}};
static nowtext_question g_question;
static nowtext_answer g_answer;
static nowtext_row g_trouble;
static nowtext_row g_work;
static nowtext_row g_landed;
static nowtext_row g_waiting[WAITS];
static char g_room[ROOM];

static void ask_all(void) {
    g_question = nowtext_kit_question();
    g_trouble = nowtext_kit_row(0, "The disk is full", "", 12);
    g_work = nowtext_kit_row(7, "Read the notes", "demo", 35);
    g_work.kind = core_str_from_cstr("writer");
    g_work.folders = folders;
    g_work.folder_count = FOLDERS;
    g_work.sign_ms = g_question.now_ms - 720000u;
    g_landed = nowtext_kit_row(44, "Shorter names", "demo", 5);
    g_waiting[0] = nowtext_kit_row(30, "Build the page", "demo", 3);
    g_waiting[0].waits_for = NOWTEXT_MACHINE;
    g_waiting[1] = nowtext_kit_row(21, "Approve the price", "demo", 40);
    g_waiting[1].waits_for = NOWTEXT_PERSON;
    g_waiting[1].for_asker = true;
    g_question.trouble = (nowtext_list){.rows = &g_trouble, .count = 1};
    g_question.work = (nowtext_list){.rows = &g_work, .count = 1};
    g_question.landed = (nowtext_list){.rows = &g_landed, .count = 1};
    g_question.waiting = (nowtext_list){.rows = g_waiting, .count = 2};
}

static void check_counts(ctest_t *test, uint32_t shown) {
    for (uint32_t section = 0; section < NOWTEXT_SECTIONS; section++) {
        CHECK_EQ_U64(test, g_answer.shown[section], shown);
        CHECK_EQ_U64(test, g_answer.left_out[section], 0);
    }
    CHECK_EQ_U64(test, g_answer.after_now, 0);
}

static void t_all_sections_together(ctest_t *test) {
    ask_all();
    CHECK_EQ_STR(test, nowtext_kit_text(&g_question, &g_answer).ptr,
                 "True at 2026-12-24 19:14 UTC, after event 4711.\n"
                 "Trouble:\n- The disk is full, for 12 min\n"
                 "Waits for a person:\n- #21 Approve the price (demo), for you, 40 min\n"
                 "At work:\n- #7 Read the notes (demo, writer) in lib/a, lib/b/c and 1 more, 35 min, silent for 12 min\n"
                 "Landed:\n- #44 Shorter names (demo), 5 min ago\n"
                 "Waits for something else:\n- #30 Build the page (demo), waits for a machine, 3 min\n");
    CHECK_EQ_U64(test, nowtext_kit_text(&g_question, &g_answer).len, 384);
    check_counts(test, 1);
}

static void t_trouble_alone(ctest_t *test) {
    ask_all();
    g_question = nowtext_kit_question();
    g_question.trouble = (nowtext_list){.rows = &g_trouble, .count = 1};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Trouble:\n- The disk is full, for 12 min\n");
    g_trouble.project = core_str_from_cstr("demo");
    g_trouble.number = 5;
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Trouble:\n- The disk is full (demo), for 12 min\n");
}

static void t_what_waits_for_the_asker_stands_first(ctest_t *test) {
    g_question = nowtext_kit_question();
    g_waiting[0] = nowtext_kit_row(1, "One", "demo", 1);
    g_waiting[1] = nowtext_kit_row(2, "Two", "demo", 9);
    g_waiting[0].waits_for = NOWTEXT_PERSON;
    g_waiting[1].waits_for = NOWTEXT_PERSON;
    g_waiting[1].for_asker = true;
    g_question.waiting = (nowtext_list){.rows = g_waiting, .count = 2};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Waits for a person:\n- #2 Two (demo), for you, 9 min\n- #1 One (demo), 1 min\n");
}

static void t_at_work_leaves_out_what_is_empty(ctest_t *test) {
    static nowtext_row rows[3];
    g_question = nowtext_kit_question();
    rows[0] = nowtext_kit_row(7, "Read", "demo", 35);
    rows[0].kind = core_str_from_cstr("writer");
    rows[1] = nowtext_kit_row(8, "Write", "", 2);
    rows[2] = nowtext_kit_row(0, "", "", 1);
    g_question.work = (nowtext_list){.rows = rows, .count = 3};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "At work:\n- without a title, 1 min\n- #8 Write, 2 min\n- #7 Read (demo, writer), 35 min\n");
    rows[1].kind = core_str_from_cstr("reader");
    g_question.work = (nowtext_list){.rows = &rows[1], .count = 1};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "At work:\n- #8 Write (reader), 2 min\n");
}

static void t_landed_with_the_newest_first(ctest_t *test) {
    static nowtext_row rows[3];
    g_question = nowtext_kit_question();
    rows[0] = nowtext_kit_row(1, "Old", "demo", 9);
    rows[1] = nowtext_kit_row(2, "New", "demo", 0);
    rows[2] = nowtext_kit_row(3, "Same", "", 0);
    g_question.landed = (nowtext_list){.rows = rows, .count = 3};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Landed:\n- #2 New (demo), 0 min ago\n- #3 Same, 0 min ago\n- #1 Old (demo), 9 min ago\n");
}

static void t_what_else_waits(ctest_t *test) {
    static const nowtext_wait waits[WAITS] = {NOWTEXT_NOT_SAID, NOWTEXT_ITEM, NOWTEXT_MACHINE, NOWTEXT_LIMIT, (nowtext_wait)9};
    g_question = nowtext_kit_question();
    for (uint32_t index = 0; index < WAITS; index++) {
        g_waiting[index] = nowtext_kit_row(index + 1u, "Wait", "demo", index + 1u);
        g_waiting[index].waits_for = waits[index];
    }
    g_question.waiting = (nowtext_list){.rows = g_waiting, .count = WAITS};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Waits for something else:\n"
                 "- #1 Wait (demo), waits, 1 min\n"
                 "- #2 Wait (demo), waits for another item, 2 min\n"
                 "- #3 Wait (demo), waits for a machine, 3 min\n"
                 "- #4 Wait (demo), waits for a limit, 4 min\n"
                 "- #5 Wait (demo), waits, 5 min\n");
}

static void t_nothing_is_said_when_nothing_is_there(ctest_t *test) {
    g_question = nowtext_kit_question();
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Nothing is going on.\n");
    check_counts(test, 0);
}

static void t_a_list_that_is_not_known_says_so(ctest_t *test) {
    g_question = nowtext_kit_question();
    g_question.landed.unknown = true;
    g_question.waiting.unknown = true;
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Waits for a person: not known yet.\nLanded: not known yet.\nWaits for something else: not known yet.\n");
    g_question.trouble.unknown = true;
    g_question.work.unknown = true;
    g_question.folder = core_str_from_cstr("lib");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Only folder lib.\nTrouble: not known yet.\nAt work: not known yet.\n");
    check_counts(test, 0);
}

static void check_refused(ctest_t *test, size_t cap) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, g_room, cap));
    core_buf_put_str(&into, core_str_from_cstr("ab"));
    g_answer = (nowtext_answer){.shown = {1, 1, 1, 1, 1}, .left_out = {1, 1, 1, 1, 1}, .after_now = 1};
    CHECK(test, !nowtext_write(&g_question, &into, &g_answer));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "ab");
    CHECK(test, !core_buf_overflow(&into));
    check_counts(test, 0);
}

static void t_r7_without_the_number_of_the_last_event_there_is_no_text(ctest_t *test) {
    ask_all();
    g_question.last_event = 0;
    check_refused(test, sizeof g_room);
    ask_all();
    g_question.now_ms = 0;
    check_refused(test, sizeof g_room);
}

static void t_the_borders_of_the_time(ctest_t *test) {
    g_question = (nowtext_question){.now_ms = 1, .last_event = 1};
    CHECK_EQ_STR(test, nowtext_kit_text(&g_question, &g_answer).ptr, "True at 1970-01-01 00:00 UTC, after event 1.\nNothing is going on.\n");
    g_question = (nowtext_question){.now_ms = 7258118399999u, .last_event = UINT64_MAX};
    CHECK_EQ_STR(test, nowtext_kit_text(&g_question, &g_answer).ptr,
                 "True at 2199-12-31 23:59 UTC, after event 18446744073709551615.\nNothing is going on.\n");
    g_question.now_ms = 7258118400000u;
    check_refused(test, sizeof g_room);
}

static void t_silent_after_more_than_10_minutes(ctest_t *test) {
    static const silent_case ages[AGES] = {{600000, "At work:\n- #1 A, 120 min\n"},
                                           {600001, "At work:\n- #1 A, 120 min, silent for 10 min\n"},
                                           {659999, "At work:\n- #1 A, 120 min, silent for 10 min\n"},
                                           {660000, "At work:\n- #1 A, 120 min, silent for 11 min\n"}};
    g_question = nowtext_kit_question();
    g_work = nowtext_kit_row(1, "A", "", 120);
    g_question.work = (nowtext_list){.rows = &g_work, .count = 1};
    for (uint32_t index = 0; index < AGES; index++) {
        g_work.sign_ms = g_question.now_ms - ages[index].age_ms;
        CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), ages[index].text);
    }
    g_work.since_ms = g_question.now_ms - 60000u;
    g_work.sign_ms = 0;
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "At work:\n- #1 A, 1 min\n");
    g_work.since_ms = g_question.now_ms - 59999u;
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "At work:\n- #1 A, 0 min\n");
}

static void t_times_after_now_are_0_and_counted(ctest_t *test) {
    g_question = nowtext_kit_question();
    g_work = nowtext_kit_row(1, "A", "", 0);
    g_work.since_ms = g_question.now_ms + 1u;
    g_work.sign_ms = g_question.now_ms + 5u;
    g_landed = nowtext_kit_row(2, "B", "", 0);
    g_landed.since_ms = g_question.now_ms + 90000u;
    g_landed.sign_ms = g_question.now_ms + 90000u;
    g_question.work = (nowtext_list){.rows = &g_work, .count = 1};
    g_question.landed = (nowtext_list){.rows = &g_landed, .count = 1};
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "At work:\n- #1 A, 0 min\nLanded:\n- #2 B, 0 min ago\nTimes after now, shown as 0 min: 3.\n");
    CHECK_EQ_U64(test, g_answer.after_now, 3);
}

static void t_a_buffer_that_is_too_small(ctest_t *test) {
    core_buf_t into;
    g_question = nowtext_kit_question();
    CHECK(test, core_buf_init(&into, g_room, 4000));
    CHECK(test, !nowtext_write(&g_question, &into, &g_answer));
    CHECK_EQ_U64(test, core_buf_len(&into), 0);
    check_refused(test, 4002);
    CHECK(test, core_buf_init(&into, g_room, 4003));
    core_buf_put_str(&into, core_str_from_cstr("ab"));
    CHECK(test, nowtext_write(&g_question, &into, &g_answer));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "abTrue at 2026-12-24 19:14 UTC, after event 4711.\nNothing is going on.\n");
}

static void t_a_buffer_that_has_run_over_stays_as_it_is(ctest_t *test) {
    core_buf_t into;
    g_question = nowtext_kit_question();
    CHECK(test, core_buf_init(&into, g_room, sizeof g_room));
    core_buf_put(&into, NULL, 1);
    CHECK(test, core_buf_overflow(&into));
    CHECK(test, !nowtext_write(&g_question, &into, &g_answer));
    CHECK_EQ_U64(test, core_buf_len(&into), 0);
}

CTEST_SUITE("nowtext_section", {"all_sections_together", t_all_sections_together}, {"trouble_alone", t_trouble_alone},
            {"what_waits_for_the_asker_stands_first", t_what_waits_for_the_asker_stands_first},
            {"at_work_leaves_out_what_is_empty", t_at_work_leaves_out_what_is_empty},
            {"landed_with_the_newest_first", t_landed_with_the_newest_first}, {"what_else_waits", t_what_else_waits},
            {"nothing_is_said_when_nothing_is_there", t_nothing_is_said_when_nothing_is_there},
            {"a_list_that_is_not_known_says_so", t_a_list_that_is_not_known_says_so},
            {"r7_without_the_number_of_the_last_event_there_is_no_text", t_r7_without_the_number_of_the_last_event_there_is_no_text},
            {"the_borders_of_the_time", t_the_borders_of_the_time},
            {"silent_after_more_than_10_minutes", t_silent_after_more_than_10_minutes},
            {"times_after_now_are_0_and_counted", t_times_after_now_are_0_and_counted},
            {"a_buffer_that_is_too_small", t_a_buffer_that_is_too_small},
            {"a_buffer_that_has_run_over_stays_as_it_is", t_a_buffer_that_has_run_over_stays_as_it_is})
