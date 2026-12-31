#include <string.h>

#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_OLD_ROUNDS = 40,
    LOOPWORK_OLD_FEW = 4,
    LOOPWORK_OLD_ROUND_MS = 1000,
    LOOPWORK_OLD_HOUR_MS = 3600000,
    LOOPWORK_OLD_PAUSE_MS = 600000,
    LOOPWORK_OLD_LITTLE = 10,
    LOOPWORK_OLD_STEP = 10
};

static loopwork loopwork_old_work;
static loopstage loopwork_old_stage;

static bool loopwork_old_open(void) {
    loopwork *work = &loopwork_old_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    memset(work->last_ms, 0, sizeof work->last_ms);
    work->ask_closed_from = 0;
    return loopwork_open(work, &loopwork_old_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_old_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_old_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_old_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_old_stage.now += LOOPWORK_OLD_ROUND_MS;
        loopwork_round(&loopwork_old_work);
    }
}

static bool loopwork_old_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_OLD_ROUNDS && loopwork_old_ticket()->state != state; round++) loopwork_old_rounds(1);
    return loopwork_old_ticket()->state == state;
}

static bool loopwork_old_begin(void) {
    loopstage_init(&loopwork_old_stage);
    return loopwork_old_open() && loopwork_old_until(LOOPBOOK_READING);
}

static void loopwork_old_say(const char *word) {
    loopstage_say(&loopwork_old_stage, loopwork_old_ticket()->run, loopwork_old_ticket()->digest, word);
}

static bool loopwork_old_two(void) {
    if (!loopwork_old_begin()) return false;
    loopwork_old_say("no");
    return loopwork_old_until(LOOPBOOK_NO) && loopwork_old_until(LOOPBOOK_READING) && loopwork_old_ticket()->run == loopwork_old_stage.run[1].run;
}

static bool loopwork_old_has(const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_old_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("journal.jsonl"), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return core_str_find((core_str_t){text, length}, core_str_from_cstr(words)) != CORE_NPOS;
}

static void loopwork_old_stays(ctest_t *test) {
    loopwork_old_stage.now += 9 * (int64_t)LOOPWORK_OLD_HOUR_MS;
    loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 0);
}

static void an_old_try_goes_after_its_hours_and_once(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.now += 2 * (int64_t)LOOPWORK_OLD_HOUR_MS;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 0);
    loopwork_old_stage.now += LOOPWORK_OLD_HOUR_MS;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
    CHECK_EQ_I64(test, loopwork_old_stage.discarded, LOOPSTAGE_FIRST_RUN);
    CHECK(test, !loopwork_old_has("\"what\":\"discarded\""));
    loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
    loopwork_old_rounds(1);
    CHECK(test, loopwork_old_has("\"what\":\"discarded\",\"run\":20,\"bytes\":423"));
    CHECK(test, loopwork_old_open());
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
}

static void a_discard_that_fails_is_asked_for_again(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
    loopwork_old_stage.discard_fails = true;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
    loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 2);
    CHECK(test, !loopwork_old_has("\"what\":\"discarded\""));
    loopwork_old_stage.discard_fails = false;
    loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
    loopwork_old_rounds(1);
    loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
    loopwork_old_rounds(1);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 3);
    CHECK(test, loopwork_old_has("\"what\":\"discarded\",\"run\":20,\"bytes\":423"));
}

static void a_run_the_factory_does_not_know_leaves_the_list(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
    loopwork_old_stage.breaks_only = "run";
    loopwork_old_stage.factory_code = 1;
    loopwork_old_rounds(1);
    CHECK_EQ_U64(test, loopwork_old_work.book.olds, 2);
    loopwork_old_stage.factory_code = 0;
    loopwork_old_stage.run[0].run = 1;
    loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
    loopwork_old_rounds(1);
    CHECK_EQ_U64(test, loopwork_old_work.book.olds, 1);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 0);
    CHECK(test, loopwork_old_has("the factory does not know it"));
}

static void with_little_disk_the_hours_do_not_count(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
    CHECK_EQ_I64(test, loopwork_old_stage.discarded, LOOPSTAGE_FIRST_RUN);
    CHECK_EQ_I64(test, loopwork_old_ticket()->state, LOOPBOOK_READING);
}

static void the_oldest_goes_first_and_one_in_a_round(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_say("no");
    CHECK(test, loopwork_old_until(LOOPBOOK_NO) && loopwork_old_until(LOOPBOOK_READING));
    loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
    loopwork_old_rounds(1);
    CHECK_EQ_I64(test, loopwork_old_stage.discarded, LOOPSTAGE_FIRST_RUN);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
    loopwork_old_rounds(1);
    CHECK_EQ_I64(test, loopwork_old_stage.discarded, loopwork_old_stage.run[1].run);
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 2);
}

static void a_run_that_waits_for_its_reading_stays(ctest_t *test) {
    CHECK(test, loopwork_old_begin());
    loopwork_old_stays(test);
}

static void a_run_that_waits_for_its_next_try_stays(ctest_t *test) {
    CHECK(test, loopwork_old_begin());
    loopwork_old_stage.places = 0;
    loopwork_old_say("no");
    CHECK(test, loopwork_old_until(LOOPBOOK_NO));
    loopwork_old_stays(test);
    CHECK_EQ_I64(test, loopwork_old_ticket()->state, LOOPBOOK_NO);
    loopwork_old_stage.places = 1;
    CHECK(test, loopwork_old_until(LOOPBOOK_READING));
    CHECK_EQ_I64(test, loopwork_old_ticket()->run, loopwork_old_stage.run[1].run);
}

static void a_run_at_work_stays(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.never_ends = true;
    loopwork_old_stage.run[0].state = LOOPSTAGE_RUNNING;
    loopwork_old_stays(test);
}

static void a_run_with_a_yes_that_waits_to_land_stays(ctest_t *test) {
    loopstage_init(&loopwork_old_stage);
    loopstage_add_settings(&loopwork_old_stage, "\"deploy\":\"deploy.yml\"");
    loopwork_old_stage.deploy = "failure";
    CHECK(test, loopwork_old_open() && loopwork_old_until(LOOPBOOK_READING));
    loopwork_old_say("yes");
    CHECK(test, loopwork_old_until(LOOPBOOK_YES));
    loopwork_old_stays(test);
    CHECK_EQ_I64(test, loopwork_old_ticket()->state, LOOPBOOK_YES);
}

static void an_old_run_with_an_open_pull_request_stays(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.run[0].state = LOOPSTAGE_PUBLISHED;
    loopwork_old_stays(test);
}

static void a_run_of_somebody_else_stays(ctest_t *test) {
    static const char journal[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"started\", \"issue\": 7, \"run\": 20, \"found\": true}\n"
        "{\"at\": 1777636000, \"what\": \"no\", \"issue\": 7, \"note\": \"again\"}\n";
    loopstage_init(&loopwork_old_stage);
    loopstage_put(&loopwork_old_stage, "journal.jsonl", journal);
    loopwork_old_stage.marked = true;
    loopwork_old_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_READY};
    loopwork_old_stage.runs = 1;
    CHECK(test, loopwork_old_open() && loopwork_old_until(LOOPBOOK_READING));
    loopwork_old_stays(test);
}

static void the_last_try_set_aside_stays_until_the_issue_is_closed(ctest_t *test) {
    loopstage_init(&loopwork_old_stage);
    loopwork_old_stage.guard_code = 12;
    CHECK(test, loopwork_old_open() && loopwork_old_until(LOOPBOOK_ASIDE));
    loopwork_old_stays(test);
    loopwork_old_stage.issue_closed = true;
    loopwork_old_stage.now += LOOPWORK_OLD_HOUR_MS;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
}

static void a_refusal_is_not_written_down_and_asked_later(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopwork_old_stage.keeps_runs = true;
    loopwork_old_stays(test);
    CHECK(test, !loopwork_old_has("discarded"));
    loopwork_old_stage.keeps_runs = false;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 0);
    loopwork_old_stage.now += LOOPWORK_OLD_HOUR_MS;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
}

static void a_stop_discards_nothing(ctest_t *test) {
    CHECK(test, loopwork_old_two());
    loopstage_put(&loopwork_old_stage, "STOP", "a pause");
    loopwork_old_stays(test);
    loopstage_put(&loopwork_old_stage, "STOP", "starts: a release");
    loopwork_old_stays(test);
}

static void killed_after_any_command_a_run_goes_once(ctest_t *test) {
    enum { STEPS = 12 };
    for (uint32_t step = 1; step <= STEPS; step++) {
        CHECK(test, loopwork_old_two());
        loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
        loopwork_old_stage.dies_at = loopwork_old_stage.steps + step;
        loopwork_old_rounds(LOOPWORK_OLD_FEW);
        if (loopstage_is_dead(&loopwork_old_stage)) CHECK(test, loopstage_revive(&loopwork_old_stage) && loopwork_old_open());
        loopwork_old_stage.dies_at = 0;
        loopwork_old_rounds(LOOPWORK_OLD_FEW);
        loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
        loopwork_old_rounds(1);
        CHECK_EQ_U64(test, loopwork_old_stage.counts.discards, 1);
        CHECK(test, loopwork_old_has("\"what\":\"discarded\",\"run\":20"));
        CHECK_EQ_I64(test, loopwork_old_ticket()->state, LOOPBOOK_READING);
    }
}

static bool loopwork_old_from(const char *journal, uint32_t runs) {
    loopstage_init(&loopwork_old_stage);
    loopstage_put(&loopwork_old_stage, "journal.jsonl", journal);
    loopwork_old_stage.marked = true;
    loopwork_old_stage.runs = runs;
    return loopwork_old_open();
}

static void a_run_with_a_no_is_never_taken_for_the_new_one(ctest_t *test) {
    static const char journal[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"started\", \"issue\": 7, \"run\": 20}\n"
        "{\"at\": 1777636000, \"what\": \"no\", \"issue\": 7, \"note\": \"again\"}\n"
        "{\"at\": 1777636000, \"what\": \"started\", \"issue\": 7, \"run\": 30}\n"
        "{\"at\": 1777636000, \"what\": \"ended\", \"issue\": 7, \"run\": 30, \"kind\": \"network\", \"then\": \"again\", \"wait\": 0}\n"
        "{\"at\": 1777636000, \"what\": \"asked\", \"issue\": 7}\n";
    CHECK(test, loopwork_old_from(journal, 2));
    loopwork_old_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_GONE};
    loopwork_old_stage.run[1] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN + LOOPWORK_OLD_STEP, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_GONE};
    CHECK(test, loopwork_old_until(LOOPBOOK_READING));
    CHECK_EQ_I64(test, loopwork_old_ticket()->run, LOOPSTAGE_FIRST_RUN + 2 * LOOPWORK_OLD_STEP);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.starts, 1);
}

static bool loopwork_old_three_aside(void) {
    static const char journal[] =
        "{\"at\": 1777636000, \"what\": \"started\", \"issue\": 7, \"run\": 20}\n"
        "{\"at\": 1777636001, \"what\": \"aside\", \"issue\": 7, \"why\": \"x\"}\n"
        "{\"at\": 1777636002, \"what\": \"started\", \"issue\": 8, \"run\": 30}\n"
        "{\"at\": 1777636003, \"what\": \"aside\", \"issue\": 8, \"why\": \"x\"}\n"
        "{\"at\": 1777636004, \"what\": \"started\", \"issue\": 9, \"run\": 40}\n"
        "{\"at\": 1777636005, \"what\": \"aside\", \"issue\": 9, \"why\": \"x\"}\n";
    if (!loopwork_old_from(journal, 3)) return false;
    for (uint32_t index = 0; index < 3; index++) {
        loopwork_old_stage.run[index] =
            (loopstage_run){.run = LOOPSTAGE_FIRST_RUN + LOOPWORK_OLD_STEP * index, .issue = LOOPSTAGE_ISSUE + index, .state = LOOPSTAGE_READY};
    }
    loopwork_old_stage.places = 0;
    loopwork_old_stage.disk_gb = LOOPWORK_OLD_LITTLE;
    return true;
}

static void github_is_asked_once_in_a_round_and_rests_when_it_fails(ctest_t *test) {
    CHECK(test, loopwork_old_three_aside());
    for (uint32_t round = 1; round <= 3; round++) {
        loopwork_old_rounds(1);
        CHECK_EQ_U64(test, loopwork_old_stage.counts.looks, round);
    }
    CHECK(test, loopwork_old_three_aside());
    loopwork_old_stage.lost_issue = "7";
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.looks, 1);
    loopwork_old_stage.now += LOOPWORK_OLD_PAUSE_MS;
    loopwork_old_rounds(LOOPWORK_OLD_FEW);
    CHECK_EQ_U64(test, loopwork_old_stage.counts.looks, 3);
}

CTEST_SUITE("loopwork_old", {"an_old_try_goes_after_its_hours_and_once", an_old_try_goes_after_its_hours_and_once},
            {"a_discard_that_fails_is_asked_for_again", a_discard_that_fails_is_asked_for_again},
            {"a_run_the_factory_does_not_know_leaves_the_list", a_run_the_factory_does_not_know_leaves_the_list},
            {"with_little_disk_the_hours_do_not_count", with_little_disk_the_hours_do_not_count},
            {"the_oldest_goes_first_and_one_in_a_round", the_oldest_goes_first_and_one_in_a_round},
            {"a_run_that_waits_for_its_reading_stays", a_run_that_waits_for_its_reading_stays},
            {"a_run_that_waits_for_its_next_try_stays", a_run_that_waits_for_its_next_try_stays},
            {"a_run_at_work_stays", a_run_at_work_stays},
            {"a_run_with_a_yes_that_waits_to_land_stays", a_run_with_a_yes_that_waits_to_land_stays},
            {"an_old_run_with_an_open_pull_request_stays", an_old_run_with_an_open_pull_request_stays},
            {"a_run_of_somebody_else_stays", a_run_of_somebody_else_stays},
            {"the_last_try_set_aside_stays_until_the_issue_is_closed", the_last_try_set_aside_stays_until_the_issue_is_closed},
            {"a_refusal_is_not_written_down_and_asked_later", a_refusal_is_not_written_down_and_asked_later},
            {"a_run_with_a_no_is_never_taken_for_the_new_one", a_run_with_a_no_is_never_taken_for_the_new_one},
            {"github_is_asked_once_in_a_round_and_rests_when_it_fails", github_is_asked_once_in_a_round_and_rests_when_it_fails},
            {"a_stop_discards_nothing", a_stop_discards_nothing},
            {"killed_after_any_command_a_run_goes_once", killed_after_any_command_a_run_goes_once})
