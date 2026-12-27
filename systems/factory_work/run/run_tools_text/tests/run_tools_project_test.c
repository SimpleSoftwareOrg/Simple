#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { NOW_US = 1700000000, RUN = 9, ISSUE = 12, OTHER_ISSUE = 13, SECOND = 2 };

static char room[RUN_TOOLS_TEXT_BYTES];
static core_buf_t text;
static run_ledger_book book;

static project_book known;

static bool holds(const char *part) {
    return !core_buf_overflow(&text) && core_str_find(core_buf_str(&text), core_str_from_cstr(part)) != CORE_NPOS;
}

static void one_run_of(uint32_t project) {
    (void)core_buf_init(&text, room, sizeof room);
    book = (run_ledger_book){.used = 1, .limit = SECOND};
    book.rows[0] = (run_ledger_row){.run_id = RUN, .issue = ISSUE, .phase = RUN_PHASE_RUNNING, .project = project};
}

static void knows(uint32_t project, const char *repository) {
    memset(&known, 0, sizeof known);
    known.count = 1;
    known.rows[0].facts = (project_set){.project = project, .repository_bytes = strlen(repository) & UINT16_MAX, .state = PROJECT_OPEN};
    memcpy(known.rows[0].repository, repository, known.rows[0].facts.repository_bytes);
}

static void t_a_known_project_is_named_with_its_repository(ctest_t *test) {
    run_tools_row_view view = {.row = &book.rows[0], .book = &book, .projects = &known, .now_us = NOW_US};
    run_answered answer = {.run_id = RUN, .issue = OTHER_ISSUE, .verb = RUN_VERB_START, .answer = RUN_ANSWER_BUSY};
    knows(SECOND, "someone/kettle");
    one_run_of(SECOND);
    run_tools_say_runs(&text, &view);
    CHECK(test, holds("run 9: issue 12 of project 2 (someone/kettle), running"));
    one_run_of(SECOND);
    run_tools_say_run(&text, &view);
    CHECK(test, holds("issue: 12\nproject: 2 (someone/kettle)\nstate: running"));
    one_run_of(SECOND);
    run_tools_say_answer(&text, &answer, &view);
    CHECK(test, holds("is working on issue 12 of project 2 (someone/kettle), and"));
}

static void t_a_start_in_a_held_project_is_refused_in_words(ctest_t *test) {
    run_answered answer = {.issue = ISSUE, .verb = RUN_VERB_START, .answer = RUN_ANSWER_REFUSED};
    run_tools_row_view view = {.book = &book};
    one_run_of(SECOND);
    run_tools_say_answer(&text, &answer, &view);
    CHECK(test, holds("refused: the project of this issue is held or closed, so no new run starts in it"));
    answer.verb = RUN_VERB_RETRY;
    one_run_of(SECOND);
    run_tools_say_answer(&text, &answer, &view);
    CHECK(test, holds("refused: the project of this issue is held or closed, so no new run starts in it"));
    answer.verb = RUN_VERB_STOP;
    one_run_of(SECOND);
    run_tools_say_answer(&text, &answer, &view);
    CHECK(test, holds("refused: a value was not allowed"));
}

static void t_a_repository_shows_no_hidden_characters(ctest_t *test) {
    run_tools_row_view view = {.row = &book.rows[0], .book = &book, .projects = &known, .now_us = NOW_US};
    knows(SECOND, "some\none/ket\x1btle");
    one_run_of(SECOND);
    run_tools_say_run(&text, &view);
    CHECK(test, holds("project: 2 (some one/ket tle)\n"));
    knows(SECOND, "someone/kettle");
    known.rows[0].repository[strlen("someone")] = 0;
    one_run_of(SECOND);
    run_tools_say_run(&text, &view);
    CHECK(test, holds("project: 2 (someone)\n"));
}

static void t_the_list_and_the_run_name_another_project(ctest_t *test) {
    run_tools_row_view view = {.row = &book.rows[0], .now_us = NOW_US};
    one_run_of(SECOND);
    run_tools_say_runs(&text, &(run_tools_row_view){.book = &book, .now_us = NOW_US});
    CHECK(test, holds("run 9: issue 12 of project 2, running"));
    one_run_of(SECOND);
    run_tools_say_run(&text, &view);
    CHECK(test, holds("run: 9\nissue: 12\nproject: 2\nstate: running"));
}

static void t_project_one_is_not_named(ctest_t *test) {
    run_tools_row_view view = {.row = &book.rows[0], .now_us = NOW_US};
    one_run_of(RUN_PROJECT_FIRST);
    run_tools_say_runs(&text, &(run_tools_row_view){.book = &book, .now_us = NOW_US});
    CHECK(test, holds("run 9: issue 12, running"));
    one_run_of(0);
    run_tools_say_run(&text, &view);
    CHECK(test, holds("run: 9\nissue: 12\nstate: running"));
}

static void t_a_busy_place_names_the_project_of_its_run(ctest_t *test) {
    run_answered answer = {.run_id = RUN, .issue = OTHER_ISSUE, .verb = RUN_VERB_START, .answer = RUN_ANSWER_BUSY};
    one_run_of(SECOND);
    run_tools_say_answer(&text, &answer, &(run_tools_row_view){.book = &book});
    CHECK(test, holds("busy: run 9 is working on issue 12 of project 2, and no more runs start at once"));
}

CTEST_SUITE("run_tools_project",
            {"a_repository_shows_no_hidden_characters", t_a_repository_shows_no_hidden_characters},
            {"the_list_and_the_run_name_another_project", t_the_list_and_the_run_name_another_project},
            {"project_one_is_not_named", t_project_one_is_not_named},
            {"a_busy_place_names_the_project_of_its_run", t_a_busy_place_names_the_project_of_its_run},
            {"a_known_project_is_named_with_its_repository", t_a_known_project_is_named_with_its_repository},
            {"a_start_in_a_held_project_is_refused_in_words", t_a_start_in_a_held_project_is_refused_in_words})
