#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_LEAVE_ROUNDS = 60, LOOPWORK_LEAVE_ROUND_MS = 400000, LOOPWORK_LEAVE_FEW = 5, LOOPWORK_LEAVE_SECOND_RUN = 30 };

typedef struct loopwork_leave_row {
    bool moved;
    bool green;
    bool queued;
    bool closed;
    const char *said;
} loopwork_leave_row;

static const loopwork_leave_row loopwork_leave_rows[] = {
    {.moved = true, .said = "HAND #7 pull request #1020: somebody changed its branch, so it is left alone"},
    {.green = true, .said = "HAND #7 pull request #1020: its check is not red any more, so it is left alone"},
    {.queued = true, .said = "HAND #7 pull request #1020: somebody put it into the merge queue, so it is left alone"},
    {.closed = true, .said = "HAND #7 pull request #1020: a person closed it, so nothing more is done"},
};

static loopwork loopwork_leave_work;
static loopstage loopwork_leave_stage;

static bool loopwork_leave_open(void) {
    loopwork *work = &loopwork_leave_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_leave_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_leave_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_leave_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_leave_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_leave_stage.now += LOOPWORK_LEAVE_ROUND_MS;
        loopwork_round(&loopwork_leave_work);
    }
}

static bool loopwork_leave_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_LEAVE_ROUNDS && loopwork_leave_ticket()->state != state; round++) loopwork_leave_rounds(1);
    return loopwork_leave_ticket()->state == state;
}

static bool loopwork_leave_has(const char *file, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_leave_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr(file), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return looptext_has((core_str_t){text, length}, words);
}

static void loopwork_leave_says(const char *word) {
    loopstage_say(&loopwork_leave_stage, loopwork_leave_ticket()->run, loopwork_leave_ticket()->digest, word);
}

static void loopwork_leave_stop(const char *words) {
    const ports_kfs_t home = simfs_port(&loopwork_leave_stage.home.files);
    if (words != NULL) loopstage_put(&loopwork_leave_stage, "STOP", words);
    else (void)home.ops->remove(home.ctx, core_str_from_cstr("STOP"));
}

static bool loopwork_leave_red_after(const loopstage_run *first) {
    loopstage_init(&loopwork_leave_stage);
    if (first != NULL) loopwork_leave_stage.run[loopwork_leave_stage.runs++] = *first;
    loopwork_leave_stage.red = true;
    loopwork_leave_stage.reds = 1;
    loopwork_leave_stage.log = "ci green\tstep\t2026-05-01T12:00:00.1234567Z 3 is not 4\n";
    if (!loopwork_leave_open() || !loopwork_leave_until(LOOPBOOK_READING)) return false;
    loopwork_leave_says("yes");
    return loopwork_leave_until(LOOPBOOK_NO);
}

static bool loopwork_leave_red(void) {
    return loopwork_leave_red_after(NULL);
}

static bool loopwork_leave_between(void) {
    if (!loopwork_leave_red()) return false;
    loopwork_leave_stage.never_ends = true;
    if (!loopwork_leave_until(LOOPBOOK_WORKS)) return false;
    loopwork_leave_stop("a pause");
    return true;
}

static void loopwork_leave_meanwhile(const loopwork_leave_row *row) {
    loopwork_leave_stage.run[0].moved = row->moved;
    loopwork_leave_stage.run[0].queued = row->queued;
    loopwork_leave_stage.run[0].closed = row->closed;
    loopwork_leave_stage.queue_waits = row->queued;
    if (row->green) loopwork_leave_stage.red = false;
}

static void a_pull_request_that_changed_gets_no_other_try(ctest_t *test) {
    for (size_t row = 0; row + 1u < sizeof loopwork_leave_rows / sizeof loopwork_leave_rows[0]; row++) {
        CHECK(test, loopwork_leave_red());
        loopwork_leave_meanwhile(&loopwork_leave_rows[row]);
        CHECK(test, loopwork_leave_until(LOOPBOOK_ASIDE));
        loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
        CHECK(test, loopwork_leave_has("asks.log", loopwork_leave_rows[row].said));
        CHECK_EQ_U64(test, loopwork_leave_stage.counts.starts, 1);
        CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 0);
    }
}

static void a_pull_request_that_changed_is_not_closed(ctest_t *test) {
    for (size_t row = 0; row < sizeof loopwork_leave_rows / sizeof loopwork_leave_rows[0]; row++) {
        CHECK(test, loopwork_leave_between());
        loopwork_leave_meanwhile(&loopwork_leave_rows[row]);
        loopwork_leave_stop(NULL);
        loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
        CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
        CHECK_EQ_I64(test, loopwork_leave_ticket()->leaves, 0);
        CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_GONE);
        CHECK(test, loopwork_leave_has("asks.log", loopwork_leave_rows[row].said));
        CHECK(test, loopwork_leave_has("asks.log", "; the loop does not publish the new run\n"));
        CHECK(test, !loopwork_leave_has("asks.log", "it is a person's now"));
        CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 0);
        CHECK_EQ_U64(test, loopwork_leave_stage.counts.publishes, 1);
    }
}

static void a_merge_meanwhile_ends_the_new_run(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.run[0].merged = true;
    loopwork_leave_stop("starts: a pause");
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_RUNNING);
    loopwork_leave_stop(NULL);
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_GONE);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.publishes, 1);
    CHECK(test, loopwork_leave_has("asks.log", "HAND #7 pull request #1020: it was merged while a new run did the same change again"));
}

static void a_new_run_is_not_red_any_more(ctest_t *test) {
    static const char ended[] =
        "ready\nnot finished: the agent was stopped\nstep limit: 150\noutcome: stopped before the end\n"
        "cause: the limit of 150 steps was reached";
    CHECK(test, loopwork_leave_red());
    loopwork_leave_stage.end_state = ended;
    loopwork_leave_stage.issue_body = "Goal\\n\\n**Done when**\\n- [ ] it works\\n";
    CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
    CHECK(test, loopwork_leave_until(LOOPBOOK_NO));
    CHECK(test, !loopwork_leave_ticket()->red);
    loopwork_leave_stage.never_ends = true;
    CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.starts, 3);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 1);
}

static void a_stop_the_factory_refuses_is_told(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.run[0].closed = true;
    loopwork_leave_stage.stop_refused = true;
    loopwork_leave_stop(NULL);
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW - 1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
    loopwork_leave_rounds(1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.publishes, 1);
    CHECK(test, loopwork_leave_has("asks.log", "the loop does not publish the new run, but the factory did not stop it: look whether it still works"));
}

static void a_stop_refused_at_first_is_asked_again(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.run[0].closed = true;
    loopwork_leave_stage.stop_refused = true;
    loopwork_leave_stop(NULL);
    loopwork_leave_rounds(1);
    loopwork_leave_stage.stop_refused = false;
    loopwork_leave_rounds(1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_GONE);
    CHECK(test, loopwork_leave_has("asks.log", "; the loop does not publish the new run\n"));
}

static void a_run_a_person_started_is_not_stopped(ctest_t *test) {
    static const loopwork_leave_row merged = {.said = "HAND #7 pull request #1020: it was merged while a new run did the same change again"};
    const size_t rows = sizeof loopwork_leave_rows / sizeof loopwork_leave_rows[0];
    for (size_t row = 0; row <= rows; row++) {
        const loopwork_leave_row *now = row < rows ? &loopwork_leave_rows[row] : &merged;
        CHECK(test, loopwork_leave_red());
        loopwork_leave_stage.never_ends = true;
        loopwork_leave_stage.run[1] = (loopstage_run){.run = LOOPWORK_LEAVE_SECOND_RUN, .issue = LOOPSTAGE_ISSUE, .tree = true};
        loopwork_leave_stage.runs = 2;
        loopwork_leave_meanwhile(now);
        loopwork_leave_stage.run[0].merged = row == rows;
        CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
        CHECK(test, loopwork_leave_until(LOOPBOOK_ASIDE));
        CHECK_EQ_I64(test, loopwork_leave_ticket()->run, LOOPWORK_LEAVE_SECOND_RUN);
        CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_RUNNING);
        CHECK(test, loopwork_leave_has("asks.log", now->said));
        CHECK(test, loopwork_leave_has("asks.log", "does not stop it, because a person may have started it"));
    }
}

static void an_own_run_after_a_persons_run_is_stopped(ctest_t *test) {
    const loopstage_run first = {.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .tree = true};
    CHECK(test, loopwork_leave_red_after(&first));
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.starts, 0);
    loopwork_leave_stage.never_ends = true;
    CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
    loopwork_leave_stage.run[0].closed = true;
    CHECK(test, loopwork_leave_until(LOOPBOOK_ASIDE));
    CHECK_EQ_I64(test, loopwork_leave_ticket()->run, LOOPWORK_LEAVE_SECOND_RUN);
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_GONE);
    CHECK(test, loopwork_leave_has("asks.log", "; the loop does not publish the new run\n"));
}

static void a_new_run_nobody_can_look_at_waits(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.run[0].closed = true;
    loopwork_leave_stage.breaks_only = "run";
    loopwork_leave_stage.factory_code = 2;
    loopwork_leave_stop(NULL);
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_RUNNING);
    CHECK(test, !loopwork_leave_has("asks.log", "pull request #1020"));
    loopwork_leave_stage.factory_code = 0;
    CHECK(test, loopwork_leave_until(LOOPBOOK_ASIDE));
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_GONE);
}

static void a_new_run_that_has_ended_is_not_stopped(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.run[0].closed = true;
    loopwork_leave_stage.run[1].state = LOOPSTAGE_READY;
    loopwork_leave_stage.stop_refused = true;
    loopwork_leave_stop(NULL);
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
    CHECK(test, loopwork_leave_has("asks.log", "; the loop does not publish the new run\n"));
}

static void a_new_run_set_aside_names_the_open_pull_request(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.end_state = "stopped";
    loopwork_leave_stage.never_ends = false;
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->leaves, 0);
    CHECK(test, loopwork_leave_has("asks.log", "HAND #7 pull request #1020: its check was red, and the loop did not close it"));
    CHECK(test, !loopwork_leave_stage.run[0].closed);
}

static void a_red_one_is_named_when_its_issue_is_lost(ctest_t *test) {
    CHECK(test, loopwork_leave_red());
    loopwork_leave_stage.lost_issue = "7";
    CHECK(test, loopwork_leave_until(LOOPBOOK_ASIDE));
    CHECK(test, loopwork_leave_has("asks.log", "HAND #7 pull request #1020 is red; the issue cannot be read"));
}

static void a_pull_request_opened_again_stays_open(ctest_t *test) {
    CHECK(test, loopwork_leave_red());
    loopwork_leave_stage.never_ends = true;
    CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
    loopwork_leave_rounds(1);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 1);
    loopwork_leave_stage.run[0].closed = false;
    CHECK(test, loopwork_leave_open());
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
}

static void a_close_refused_for_good_is_for_a_person(ctest_t *test) {
    CHECK(test, loopwork_leave_red());
    loopwork_leave_stage.close_refused = true;
    loopwork_leave_stage.never_ends = true;
    CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW - 1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
    loopwork_leave_rounds(1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_ASIDE);
    CHECK(test, loopwork_leave_has("asks.log", "HAND #7 pull request #1020: it cannot be closed: gh pr"));
    CHECK_EQ_I64(test, loopwork_leave_stage.run[1].state, LOOPSTAGE_GONE);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.tells, 0);
}

static void a_reason_that_could_not_be_written_is_told(ctest_t *test) {
    CHECK(test, loopwork_leave_red());
    loopwork_leave_stage.refused = "comment";
    loopwork_leave_stage.never_ends = true;
    CHECK(test, loopwork_leave_until(LOOPBOOK_WORKS));
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    CHECK(test, loopwork_leave_stage.run[0].closed);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 1);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->leaves, 0);
    CHECK(test, loopwork_leave_has("asks.log", "HAND #7 pull request #1020: it was closed, but the comment that says why"));
}

static void an_old_pull_request_nobody_can_read_stays_open(ctest_t *test) {
    CHECK(test, loopwork_leave_between());
    loopwork_leave_stage.refused = "graphql";
    loopwork_leave_stage.never_ends = false;
    loopwork_leave_stop(NULL);
    loopwork_leave_rounds(LOOPWORK_LEAVE_ROUNDS);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->leaves, 1020);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 0);
}

static bool loopwork_leave_person_and_no(const char *again) {
    loopstage_init(&loopwork_leave_stage);
    loopwork_leave_stage.again_refused = again;
    if (!loopwork_leave_open() || !loopwork_leave_until(LOOPBOOK_READING)) return false;
    loopwork_leave_stage.run[0].state = LOOPSTAGE_PUBLISHED;
    loopwork_leave_rounds(LOOPWORK_LEAVE_FEW);
    loopwork_leave_says("no");
    return loopwork_leave_ticket()->pull > 0 && loopwork_leave_until(LOOPBOOK_NO);
}

static void a_no_of_a_reader_is_no_red_check(ctest_t *test) {
    static const char *const said[] = {"ASIDE #7 run 20: no other try: refused: the run is published", "ASIDE #7 run 20: the reader said no, no tries left"};
    for (size_t row = 0; row < sizeof said / sizeof said[0]; row++) {
        CHECK(test, loopwork_leave_person_and_no("refused: the run is published"));
        if (row == 1) loopwork_leave_work.conf.number[LOOPCONF_TRIES] = 1;
        CHECK(test, loopwork_leave_until(LOOPBOOK_ASIDE));
        CHECK_EQ_U64(test, loopwork_leave_work.book.results, 1);
        CHECK(test, loopwork_leave_has("asks.log", said[row]));
        CHECK(test, !loopwork_leave_has("asks.log", "is red"));
    }
}

static void a_pull_request_of_a_person_stays_open(ctest_t *test) {
    CHECK(test, loopwork_leave_person_and_no(NULL));
    CHECK(test, loopwork_leave_until(LOOPBOOK_READING));
    CHECK_EQ_I64(test, loopwork_leave_ticket()->run, LOOPWORK_LEAVE_SECOND_RUN);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.leaves, 0);
    CHECK_EQ_U64(test, loopwork_leave_stage.counts.tells, 0);
}

static void an_old_journal_closes_nothing(ctest_t *test) {
    static const char journal[] =
        "{\"at\":1,\"what\":\"asked\",\"issue\":7}\n{\"at\":2,\"what\":\"started\",\"issue\":7,\"run\":20}\n"
        "{\"at\":3,\"what\":\"asked_reading\",\"issue\":7,\"digest\":\"d\"}\n{\"at\":4,\"what\":\"pull\",\"issue\":7,\"pull\":1020,\"head\":\"head\"}\n"
        "{\"at\":5,\"what\":\"no\",\"issue\":7,\"note\":\"do it\"}\n{\"at\":6,\"what\":\"started\",\"issue\":7,\"run\":30,\"found\":true}\n";
    loopstage_init(&loopwork_leave_stage);
    loopwork_leave_stage.red = true;
    loopstage_put(&loopwork_leave_stage, "journal.jsonl", journal);
    CHECK(test, loopwork_leave_open());
    CHECK_EQ_I64(test, loopwork_leave_ticket()->state, LOOPBOOK_WORKS);
    CHECK_EQ_I64(test, loopwork_leave_ticket()->leaves, 0);
}

CTEST_SUITE("loopwork_leave", {"a_pull_request_that_changed_gets_no_other_try", a_pull_request_that_changed_gets_no_other_try},
            {"a_pull_request_that_changed_is_not_closed", a_pull_request_that_changed_is_not_closed},
            {"a_merge_meanwhile_ends_the_new_run", a_merge_meanwhile_ends_the_new_run},
            {"a_new_run_is_not_red_any_more", a_new_run_is_not_red_any_more},
            {"a_stop_the_factory_refuses_is_told", a_stop_the_factory_refuses_is_told},
            {"a_stop_refused_at_first_is_asked_again", a_stop_refused_at_first_is_asked_again},
            {"a_run_a_person_started_is_not_stopped", a_run_a_person_started_is_not_stopped},
            {"an_own_run_after_a_persons_run_is_stopped", an_own_run_after_a_persons_run_is_stopped},
            {"a_new_run_nobody_can_look_at_waits", a_new_run_nobody_can_look_at_waits},
            {"a_new_run_that_has_ended_is_not_stopped", a_new_run_that_has_ended_is_not_stopped},
            {"a_new_run_set_aside_names_the_open_pull_request", a_new_run_set_aside_names_the_open_pull_request},
            {"a_red_one_is_named_when_its_issue_is_lost", a_red_one_is_named_when_its_issue_is_lost},
            {"a_pull_request_opened_again_stays_open", a_pull_request_opened_again_stays_open},
            {"a_close_refused_for_good_is_for_a_person", a_close_refused_for_good_is_for_a_person},
            {"a_reason_that_could_not_be_written_is_told", a_reason_that_could_not_be_written_is_told},
            {"an_old_pull_request_nobody_can_read_stays_open", an_old_pull_request_nobody_can_read_stays_open},
            {"a_no_of_a_reader_is_no_red_check", a_no_of_a_reader_is_no_red_check},
            {"a_pull_request_of_a_person_stays_open", a_pull_request_of_a_person_stays_open},
            {"an_old_journal_closes_nothing", an_old_journal_closes_nothing})
