#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { ROOM = 512, SECOND = 1000000, PULL = 812, SECOND_PROJECT = 2 };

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

static project_book projects;

static void one_project(uint32_t number, const char *repository) {
    project_row *row = &projects.rows[0];
    memset(&projects, 0, sizeof projects);
    projects.count = 1;
    row->facts = (project_set){.project = number, .state = PROJECT_OPEN, .repository_bytes = strlen(repository) & UINT16_MAX};
    memcpy(row->repository, repository, row->facts.repository_bytes);
}

static void t_a_link_goes_to_the_repository_of_the_project(ctest_t *test) {
    run_screen_sight seen = sight;
    open_with(1, 0);
    ledger.rows[0].pull = PULL;
    ledger.rows[0].project = SECOND_PROJECT;
    CHECK(test, says(run_screen_say_pull, &seen, "Pull request #812"));
    CHECK(test, says(run_screen_say_facts, &seen, "Issue #1 of project 2"));
    seen.projects = &projects;
    one_project(SECOND_PROJECT, "someone/kettle");
    CHECK(test, says(run_screen_say_pull, &seen, "Pull request #812: https://github.com/someone/kettle/pull/812"));
    CHECK(test, says(run_screen_say_facts, &seen, "Issue #1 of project 2 (someone/kettle)"));
    ledger.rows[0].project = RUN_PROJECT_FIRST;
    CHECK(test, says(run_screen_say_pull, &seen, "Pull request #812: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
    one_project(RUN_PROJECT_FIRST, "someone/clock");
    CHECK(test, says(run_screen_say_pull, &seen, "Pull request #812: https://github.com/someone/clock/pull/812"));
    CHECK(test, says(run_screen_say_facts, &seen, "Issue #1"));
}

static void two_projects(void) {
    static const char *const names[] = {"someone/clock", "someone/kettle"};
    memset(&projects, 0, sizeof projects);
    projects.count = 2;
    for (uint32_t index = 0; index < projects.count; index++) {
        project_row *row = &projects.rows[index];
        row->facts = (project_set){.project = index + 1u, .state = PROJECT_OPEN, .repository_bytes = strlen(names[index]) & UINT16_MAX};
        memcpy(row->repository, names[index], row->facts.repository_bytes);
    }
}

static bool tells(void (*words)(core_buf_t *into, const run_screen_sight *seen, const run_ledger_row *row), const run_screen_sight *seen,
                  const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, seen, &ledger.rows[0]);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static void say_log(core_buf_t *into, const run_screen_sight *seen, const run_ledger_row *row) {
    run_screen_say_log_title(into, seen, row->run_id, row);
}

static void t_each_line_of_a_run_names_its_project(ctest_t *test) {
    run_screen_sight seen = {.screen = &view, .ledger = &ledger, .issues = &issues, .projects = &projects};
    open_with(1, 0);
    two_projects();
    ledger.rows[0].pull = PULL;
    ledger.rows[0].phase = RUN_PHASE_PUBLISHED;
    CHECK(test, tells(run_screen_say_earlier, &seen, "#1 of project 1 (someone/clock), Published, pull request #812"));
    CHECK(test, tells(say_log, &seen, "Log of run 1, #1 of project 1 (someone/clock): Published"));
    ledger.rows[0].project = SECOND_PROJECT;
    CHECK(test, tells(run_screen_say_earlier, &seen,
                      "#1 of project 2 (someone/kettle), Published, pull request #812 in someone/kettle"));
    CHECK(test, tells(say_log, &seen, "Log of run 1, #1 of project 2 (someone/kettle): Published"));
    CHECK(test, tells(run_screen_say_other, &seen, "Run 1, issue #1 of project 2 (someone/kettle): Published, 0 s"));
    CHECK(test, says(run_screen_say_facts, &seen, "Issue #1 of project 2 (someone/kettle)"));
}

static void t_one_project_alone_is_not_named(ctest_t *test) {
    run_screen_sight seen = {.screen = &view, .ledger = &ledger, .issues = &issues, .projects = &projects};
    open_with(1, 0);
    one_project(RUN_PROJECT_FIRST, "someone/clock");
    ledger.rows[0].pull = PULL;
    ledger.rows[0].phase = RUN_PHASE_PUBLISHED;
    CHECK(test, tells(run_screen_say_earlier, &seen, "#1, Published, pull request #812"));
    CHECK(test, tells(run_screen_say_other, &seen, "Run 1, issue #1: Published, 0 s"));
    CHECK(test, tells(say_log, &seen, "Log of run 1, #1: Published"));
}

static void t_a_long_repository_is_cut_where_one_can_see_it(ctest_t *test) {
    run_screen_sight seen = {.screen = &view, .ledger = &ledger, .issues = &issues, .projects = &projects};
    open_with(1, 0);
    ledger.rows[0].project = SECOND_PROJECT;
    one_project(SECOND_PROJECT, "someone/456789012345678901234567890123456");
    CHECK(test, tells(run_screen_put_project, &seen, " of project 2 (someone/45678901234567890123456789012345...)"));
    one_project(SECOND_PROJECT, "someone/45678901234567890123456789012345");
    CHECK(test, tells(run_screen_put_project, &seen, " of project 2 (someone/45678901234567890123456789012345)"));
    one_project(SECOND_PROJECT, "someone/4567890123456789012345678901234\303\251" "5");
    CHECK(test, tells(run_screen_put_project, &seen, " of project 2 (someone/4567890123456789012345678901234...)"));
}

static void tried_again(uint32_t project, uint32_t at_work) {
    open_with(2, 0);
    ledger.rows[0].project = project;
    ledger.rows[1].issue = 1;
    ledger.rows[1].project = at_work;
    ledger.rows[1].phase = RUN_PHASE_RUNNING;
    view.verb = RUN_VERB_RETRY;
    view.answer = RUN_ANSWER_BUSY;
    view.again_run = 1;
    view.refused_issue = 1;
    view.refused_run = 2;
}

static void t_a_refused_retry_compares_the_project_too(ctest_t *test) {
    run_screen_sight seen = {.screen = &view, .ledger = &ledger, .issues = &issues, .projects = &projects};
    two_projects();
    tried_again(SECOND_PROJECT, SECOND_PROJECT);
    CHECK(test, says(run_screen_say_answer, &seen,
                     "Retry was refused: issue #1 of project 2 (someone/kettle) is being worked on already."));
    tried_again(SECOND_PROJECT, RUN_PROJECT_FIRST);
    CHECK(test, says(run_screen_say_answer, &seen,
                     "Retry was refused: only one run at a time is allowed now, and run 2 is at work."));
    tried_again(RUN_PROJECT_FIRST, SECOND_PROJECT);
    CHECK(test, says(run_screen_say_answer, &seen,
                     "Retry was refused: only one run at a time is allowed now, and run 2 is at work."));
    tried_again(SECOND_PROJECT, SECOND_PROJECT);
    ledger.rows[1].issue = 2;
    CHECK(test, says(run_screen_say_answer, &seen,
                     "Retry was refused: only one run at a time is allowed now, and run 2 is at work."));
}

static void t_a_press_in_a_held_project_says_why(ctest_t *test) {
    open_with(1, 0);
    view.verb = RUN_VERB_RETRY;
    view.answer = RUN_ANSWER_REFUSED;
    CHECK(test, says(run_screen_say_answer, &sight,
                     "Retry was refused: the project of this issue is held or closed, so no new run starts in it."));
    view.verb = RUN_VERB_START;
    CHECK(test, says(run_screen_say_answer, &sight,
                     "Start was refused: the project of this issue is held or closed, so no new run starts in it."));
    view.verb = RUN_VERB_STOP;
    CHECK(test, says(run_screen_say_answer, &sight, "Stop was refused: a value was not allowed."));
}

CTEST_SUITE("run_say",
            {"each_line_of_a_run_names_its_project", t_each_line_of_a_run_names_its_project},
            {"one_project_alone_is_not_named", t_one_project_alone_is_not_named},
            {"a_long_repository_is_cut_where_one_can_see_it", t_a_long_repository_is_cut_where_one_can_see_it},
            {"a_refused_retry_compares_the_project_too", t_a_refused_retry_compares_the_project_too},
            {"a_link_goes_to_the_repository_of_the_project", t_a_link_goes_to_the_repository_of_the_project},
            {"a_press_in_a_held_project_says_why", t_a_press_in_a_held_project_says_why},
            {"the_line_above_the_issue_list", t_the_line_above_the_issue_list},
            {"the_state_of_a_run", t_the_state_of_a_run},
            {"a_refused_press", t_a_refused_press},
            {"names_from_outside_are_cut_and_cleaned", t_names_from_outside_are_cut_and_cleaned},
            {"how_many_runs_stand_below", t_how_many_runs_stand_below})
