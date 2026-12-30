#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/project/catalog/tests/project_bench.h"

static project_bench_log story;
static project_book book;
static char long_note[PROJECT_NOTE_MOST + 1];

static void begin(ctest_t *test) {
    const project_bench_facts facts = {4, 1, "Clock", "someone/clock", PROJECT_OPEN, 1};
    memset(&story, 0, sizeof story);
    memset(&book, 0, sizeof book);
    CHECK(test, project_bench_set(&story, &facts));
    project_bench_fold(&book, &story, 0);
    CHECK(test, project_may_start(project_find(&book, 4)));
}

static void press(ctest_t *test, const project_held *event, const char *note) {
    uint32_t place = story.count;
    CHECK(test, project_bench_held(&story, event, note));
    project_bench_fold(&book, &story, place);
}

static project_held hold_by(uint8_t holder, uint8_t act) {
    return (project_held){.question = 7, .reference = 9, .project = 4, .person = 3, .act = act, .holder = holder, .writer = PROJECT_WRITER_PERSON,
                          .runs = act == PROJECT_HOLDS ? PROJECT_RUNS_GO_ON : PROJECT_RUNS_NOT_SAID};
}

static void t_the_book_says_who_holds_and_why(ctest_t *test) {
    project_held event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    const project_hold *hold;
    begin(test);
    press(test, &event, "until Monday");
    hold = project_hold_of(project_find(&book, 4), PROJECT_BY_PERSON);
    CHECK(test, hold != NULL);
    if (hold == NULL) return;
    CHECK_EQ_U64(test, hold->person, 3);
    CHECK_EQ_U64(test, hold->question, 7);
    CHECK_EQ_U64(test, hold->reference, 9);
    CHECK_EQ_U64(test, hold->seq, 102);
    CHECK_EQ_U64(test, hold->writer, PROJECT_WRITER_PERSON);
    CHECK_EQ_I64(test, hold->time_us, 2000000);
    CHECK(test, core_str_eq((core_str_t){hold->note, hold->note_bytes}, core_str_from_cstr("until Monday")));
}

static void t_a_held_project_starts_nothing_until_it_is_lifted(ctest_t *test) {
    project_held event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    begin(test);
    press(test, &event, "");
    CHECK(test, !project_may_start(project_find(&book, 4)));
    CHECK(test, project_is_held(project_find(&book, 4)));
    event = hold_by(PROJECT_BY_PERSON, PROJECT_LIFTS);
    press(test, &event, "");
    CHECK(test, project_may_start(project_find(&book, 4)));
    CHECK_EQ_U64(test, book.refused, 0);
}

static void t_who_lifts_takes_only_the_hold_that_is_named(ctest_t *test) {
    begin(test);
    for (uint8_t holder = PROJECT_BY_PERSON; holder <= PROJECT_BY_LIMIT; holder++) {
        project_held event = hold_by(holder, PROJECT_HOLDS);
        press(test, &event, "");
    }
    for (uint8_t holder = PROJECT_BY_LIMIT; holder >= PROJECT_BY_PERSON; holder--) {
        project_held event = hold_by(holder, PROJECT_LIFTS);
        CHECK(test, !project_may_start(project_find(&book, 4)));
        CHECK(test, project_hold_of(project_find(&book, 4), holder) != NULL);
        press(test, &event, "");
        CHECK(test, project_hold_of(project_find(&book, 4), holder) == NULL);
    }
    CHECK(test, project_may_start(project_find(&book, 4)));
}

static void t_runs_stop_only_when_a_hold_says_so(ctest_t *test) {
    project_held event = hold_by(PROJECT_BY_RELEASE, PROJECT_HOLDS);
    begin(test);
    press(test, &event, "");
    CHECK(test, !project_stops_runs(project_find(&book, 4)));
    event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    event.runs = PROJECT_RUNS_STOP;
    press(test, &event, "");
    CHECK(test, project_stops_runs(project_find(&book, 4)));
    event.act = PROJECT_LIFTS;
    press(test, &event, "");
    CHECK(test, !project_stops_runs(project_find(&book, 4)) && project_is_held(project_find(&book, 4)));
}

static void t_a_hold_stays_when_the_facts_change(ctest_t *test) {
    project_bench_facts facts = {4, 2, "Clock", "someone/clock", PROJECT_OPEN, 2};
    project_held event = hold_by(PROJECT_BY_LOOP, PROJECT_HOLDS);
    begin(test);
    press(test, &event, "");
    CHECK(test, project_bench_set(&story, &facts));
    project_bench_fold(&book, &story, 2);
    CHECK_EQ_U64(test, project_find(&book, 4)->facts.version, 2);
    CHECK(test, project_is_held(project_find(&book, 4)));
    event.act = PROJECT_LIFTS;
    press(test, &event, "");
    facts.version = 3;
    facts.state = PROJECT_CLOSED;
    CHECK(test, project_bench_set(&story, &facts));
    project_bench_fold(&book, &story, 4);
    CHECK(test, !project_is_held(project_find(&book, 4)) && !project_may_start(project_find(&book, 4)));
}

static void t_a_hold_of_an_unknown_project_is_counted(ctest_t *test) {
    project_held event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    begin(test);
    event.project = 5;
    CHECK_EQ_I64(test, project_may_hold(&book, &event), PROJECT_UNKNOWN);
    press(test, &event, "");
    CHECK_EQ_U64(test, book.refused, 1);
    CHECK(test, book.count == 1 && project_find(&book, 5) == NULL);
    CHECK(test, !project_may_start(NULL) && !project_is_held(NULL) && !project_stops_runs(NULL));
    event = hold_by(0, PROJECT_HOLDS);
    CHECK_EQ_I64(test, project_may_hold(&book, &event), PROJECT_NOT_WHOLE);
    event.holder = PROJECT_BY_LIMIT + 1;
    CHECK_EQ_I64(test, project_may_hold(&book, &event), PROJECT_NOT_WHOLE);
}

static void t_a_hold_says_what_happens_to_runs_and_a_second_one_replaces_it(ctest_t *test) {
    project_held event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    begin(test);
    event.runs = PROJECT_RUNS_NOT_SAID;
    CHECK_EQ_I64(test, project_may_hold(&book, &event), PROJECT_NOT_WHOLE);
    press(test, &event, "");
    CHECK(test, project_may_start(project_find(&book, 4)));
    event.act = PROJECT_LIFTS + 1;
    CHECK_EQ_I64(test, project_may_hold(&book, &event), PROJECT_NOT_WHOLE);
    event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    press(test, &event, "the first");
    event.runs = PROJECT_RUNS_STOP;
    press(test, &event, "");
    CHECK(test, project_stops_runs(project_find(&book, 4)));
    CHECK_EQ_U64(test, project_find(&book, 4)->holds[0].note_bytes, 0);
}

static void t_the_longest_note_is_kept_whole(ctest_t *test) {
    project_held event = hold_by(PROJECT_BY_PERSON, PROJECT_HOLDS);
    memset(long_note, 'n', PROJECT_NOTE_MOST);
    begin(test);
    press(test, &event, long_note);
    CHECK_EQ_U64(test, project_find(&book, 4)->holds[0].note_bytes, PROJECT_NOTE_MOST);
    CHECK(test, memcmp(project_find(&book, 4)->holds[0].note, long_note, PROJECT_NOTE_MOST) == 0);
}

CTEST_SUITE("project_held",
            {"the_book_says_who_holds_and_why", t_the_book_says_who_holds_and_why},
            {"a_held_project_starts_nothing_until_it_is_lifted", t_a_held_project_starts_nothing_until_it_is_lifted},
            {"who_lifts_takes_only_the_hold_that_is_named", t_who_lifts_takes_only_the_hold_that_is_named},
            {"runs_stop_only_when_a_hold_says_so", t_runs_stop_only_when_a_hold_says_so},
            {"a_hold_stays_when_the_facts_change", t_a_hold_stays_when_the_facts_change},
            {"a_hold_of_an_unknown_project_is_counted", t_a_hold_of_an_unknown_project_is_counted},
            {"a_hold_says_what_happens_to_runs_and_a_second_one_replaces_it",
             t_a_hold_says_what_happens_to_runs_and_a_second_one_replaces_it},
            {"the_longest_note_is_kept_whole", t_the_longest_note_is_kept_whole})
