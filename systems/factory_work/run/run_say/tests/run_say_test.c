#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { ROOM = 512, SECOND = 1000000 };

typedef void (*say)(core_buf_t *into, const run_screen_sight *sight);

static run_view view;
static run_ledger_book ledger;
static run_issues_book issues;
static const run_screen_sight sight = {.screen = &view, .ledger = &ledger, .issues = &issues};
static char room[ROOM];

static void open_with(uint32_t runs, uint32_t listed) {
    memset(&view, 0, sizeof view);
    memset(&ledger, 0, sizeof ledger);
    memset(&issues, 0, sizeof issues);
    ledger.used = runs;
    ledger.limit = 1;
    for (uint32_t index = 0; index < runs; index++) {
        ledger.rows[index] = (run_ledger_row){.run_id = index + 1ull, .issue = index + 1u, .phase = RUN_PHASE_FAILED};
    }
    issues.count = listed;
    issues.at_us = SECOND;
    view.now_us = SECOND;
}

static bool says(say words, const run_screen_sight *seen, const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, seen);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static bool names(void (*words)(core_buf_t *into, core_str_t part), const char *part, const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, core_str_from_cstr(part));
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_the_line_above_the_issue_list(ctest_t *test) {
    open_with(0, 20);
    CHECK(test, says(run_screen_say_listing, &sight, "No run yet: choose an issue and press Start. Open issues: 20 listed. Read just now."));
    open_with(2, 40);
    CHECK(test, says(run_screen_say_listing, &sight,
                     "Open issues: 12 listed, 28 more: type the number to start one. Read just now."));
    CHECK(test, says(run_screen_say_listing, NULL, ""));
}

static void t_the_state_of_a_run(ctest_t *test) {
    open_with(1, 0);
    CHECK(test, says(run_screen_say_phase, &sight, "Failed") && says(run_screen_say_run, &sight, "1"));
    ledger.rows[0].phase = RUN_PHASE_RUNNING;
    CHECK(test, says(run_screen_say_phase, &sight, "Running") && says(run_screen_say_stop_label, &sight, "Stop"));
    CHECK(test, says(run_screen_say_listing, &sight, "One run is at work. The form and the open issues come back here when it has ended."));
    CHECK(test, says(run_screen_say_phase, NULL, "") && says(run_screen_say_time, NULL, ""));
}

static void t_a_refused_press(ctest_t *test) {
    open_with(1, 0);
    CHECK(test, says(run_screen_say_answer, &sight, ""));
    view.verb = RUN_VERB_START;
    view.answer = RUN_ANSWER_BAD_ISSUE;
    CHECK(test, says(run_screen_say_answer, &sight, "Start was refused: the issue number must have 1 to 8 digits."));
}

static void t_names_from_outside_are_cut_and_cleaned(ctest_t *test) {
    CHECK(test, names(run_screen_say_title, "A short title", "A short title"));
    CHECK(test, names(run_screen_say_title, "123456789 123456789 123456789 123456789 123456789 123456789 123456789 123456789 1",
                      "123456789 123456789 123456789 123456789 123456789 123456789 123456789 123456789 1"));
    CHECK(test, names(run_screen_say_file, "M 3 1 lib/a\tb.c", "M +3 -1 lib/a?b.c"));
}

static void t_how_many_runs_stand_below(ctest_t *test) {
    open_with(1, 0);
    CHECK(test, run_screen_earlier(&sight) == 0u && run_screen_issues_shown(&sight) == RUN_SCREEN_ISSUES_MAX);
    open_with(4, 0);
    CHECK(test, run_screen_earlier(&sight) == 3u && run_screen_issues_shown(&sight) == RUN_SCREEN_ISSUES_FEW);
    open_with(7, 0);
    CHECK_EQ_U64(test, run_screen_earlier(&sight), RUN_SCREEN_EARLIER_MAX);
}

CTEST_SUITE("run_say",
            {"the_line_above_the_issue_list", t_the_line_above_the_issue_list},
            {"the_state_of_a_run", t_the_state_of_a_run},
            {"a_refused_press", t_a_refused_press},
            {"names_from_outside_are_cut_and_cleaned", t_names_from_outside_are_cut_and_cleaned},
            {"how_many_runs_stand_below", t_how_many_runs_stand_below})
