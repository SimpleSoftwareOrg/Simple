#include <string.h>

#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_PERSON_ROUNDS = 40, LOOPWORK_PERSON_FEW = 5, LOOPWORK_PERSON_ROUND_MS = 1000 };

static loopwork loopwork_person_work;
static loopstage loopwork_person_stage;

static const loopbook_ticket *loopwork_person_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_person_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_person_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_person_stage.now += LOOPWORK_PERSON_ROUND_MS;
        loopwork_round(&loopwork_person_work);
    }
}

static bool loopwork_person_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_PERSON_ROUNDS && loopwork_person_ticket()->state != state; round++) loopwork_person_rounds(1);
    return loopwork_person_ticket()->state == state;
}

static bool loopwork_person_begin(const char *journal) {
    loopwork *work = &loopwork_person_work;
    loopstage_init(&loopwork_person_stage);
    if (journal != NULL) loopstage_put(&loopwork_person_stage, "journal.jsonl", journal);
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_person_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_person_publishes(void) {
    loopwork_person_stage.run[0].state = LOOPSTAGE_PUBLISHED;
}

static void loopwork_person_says(const char *word) {
    loopstage_say(&loopwork_person_stage, loopwork_person_ticket()->run, loopwork_person_ticket()->digest, word);
}

static bool loopwork_person_has(const char *file, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_person_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr(file), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return core_str_find((core_str_t){text, length}, core_str_from_cstr(words)) != CORE_NPOS;
}

static bool loopwork_person_presses(bool before_the_reading) {
    if (!loopwork_person_begin(NULL)) return false;
    if (!loopwork_person_until(before_the_reading ? LOOPBOOK_WORKS : LOOPBOOK_READING)) return false;
    loopwork_person_publishes();
    loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    return true;
}

static void a_press_without_a_reader_waits_and_a_yes_queues_it(ctest_t *test) {
    static const bool before[] = {true, false};
    for (size_t index = 0; index < sizeof before / sizeof before[0]; index++) {
        CHECK(test, loopwork_person_presses(before[index]));
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_READING);
        CHECK_EQ_I64(test, loopwork_person_ticket()->pull, 1020);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
        CHECK(test, loopwork_person_has("asks.log", "READ #7 run 20"));
        loopwork_person_says("yes");
        CHECK(test, loopwork_person_until(LOOPBOOK_DONE));
        CHECK(test, loopwork_person_has("journal.jsonl", "\"by\":\"reader anna\""));
        CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 1);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.publishes, 0);
    }
}

static void a_patch_that_changes_a_judge_is_not_queued_by_a_press(ctest_t *test) {
    static const int32_t codes[] = {11, 12};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_WORKS));
        loopwork_person_stage.guard_code = codes[index];
        loopwork_person_publishes();
        CHECK(test, loopwork_person_until(LOOPBOOK_ASIDE));
        loopwork_person_says("yes");
        loopwork_person_rounds(LOOPWORK_PERSON_FEW);
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_ASIDE);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
    }
}

static void a_press_waits_for_the_answer_of_the_guard(ctest_t *test) {
    CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_WORKS));
    loopwork_person_stage.guard_code = 126;
    loopwork_person_publishes();
    loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
}

static void a_published_patch_is_the_one_that_was_read(ctest_t *test) {
    loopevent event = {.what = LOOPEVENT_ASKED_READING};
    CHECK(test, loopwork_person_presses(false));
    event.number[LOOPEVENT_ISSUE] = LOOPSTAGE_ISSUE;
    event.text[LOOPEVENT_DIGEST] = core_str_from_cstr("read before");
    CHECK(test, loopbook_fold(&loopwork_person_work.book, &event));
    loopwork_person_says("yes");
    CHECK(test, loopwork_person_until(LOOPBOOK_ASIDE));
    CHECK_EQ_STR(test, loopwork_person_ticket()->why, "the patch is not the one that was read");
    CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
}

static void a_yes_for_another_patch_queues_nothing(ctest_t *test) {
    CHECK(test, loopwork_person_presses(false));
    loopstage_say(&loopwork_person_stage, LOOPSTAGE_FIRST_RUN, "another", "yes");
    loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
}

static void a_press_does_not_lift_a_no(ctest_t *test) {
    static const bool pressed_first[] = {true, false};
    for (size_t index = 0; index < sizeof pressed_first / sizeof pressed_first[0]; index++) {
        CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_READING));
        loopwork_person_stage.places = 0;
        if (pressed_first[index]) loopwork_person_publishes();
        loopwork_person_says("no");
        CHECK(test, loopwork_person_until(LOOPBOOK_NO));
        loopwork_person_publishes();
        loopwork_person_rounds(LOOPWORK_PERSON_FEW);
        CHECK_EQ_U64(test, loopwork_person_ticket()->nos, 1);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
        loopwork_person_stage.places = 1;
        loopwork_person_rounds(LOOPWORK_PERSON_FEW);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
    }
}

static void a_pull_request_nobody_read_ends_as_the_person_ends_it(ctest_t *test) {
    CHECK(test, loopwork_person_presses(false));
    loopwork_person_stage.run[0].merged = true;
    CHECK(test, loopwork_person_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
    CHECK(test, loopwork_person_presses(false));
    loopwork_person_stage.run[0].closed = true;
    CHECK(test, loopwork_person_until(LOOPBOOK_ASIDE));
    CHECK_EQ_STR(test, loopwork_person_ticket()->why, "a person closed it");
}

static void a_press_that_is_still_at_work_sets_nothing_aside(ctest_t *test) {
    static const loopbook_state states[] = {LOOPBOOK_READING, LOOPBOOK_YES};
    for (size_t index = 0; index < sizeof states / sizeof states[0]; index++) {
        CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_READING));
        if (states[index] == LOOPBOOK_YES) loopwork_person_says("yes");
        CHECK(test, loopwork_person_until(states[index]));
        loopwork_person_stage.run[0].state = LOOPSTAGE_PUBLISHING;
        loopwork_person_rounds(LOOPWORK_PERSON_FEW);
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, states[index]);
        loopwork_person_publishes();
        loopwork_person_says("yes");
        CHECK(test, loopwork_person_until(LOOPBOOK_DONE));
        CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 1);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.publishes, 0);
    }
}

static bool loopwork_person_ends_after_a_no(bool pressed_first, bool merged) {
    if (!loopwork_person_begin(NULL) || !loopwork_person_until(LOOPBOOK_READING)) return false;
    loopwork_person_stage.places = 0;
    if (pressed_first) loopwork_person_publishes();
    if (pressed_first) loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    loopwork_person_says("no");
    if (!loopwork_person_until(LOOPBOOK_NO)) return false;
    loopwork_person_publishes();
    loopwork_person_stage.run[0].merged = merged;
    loopwork_person_stage.run[0].closed = !merged;
    loopwork_person_stage.places = 1;
    loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    return true;
}

static void a_pull_request_ended_after_a_no_starts_no_other_try(ctest_t *test) {
    static const bool pressed_first[] = {true, false};
    for (size_t index = 0; index < sizeof pressed_first / sizeof pressed_first[0]; index++) {
        CHECK(test, loopwork_person_ends_after_a_no(pressed_first[index], true));
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_DONE);
        CHECK_EQ_U64(test, loopwork_person_stage.runs, 1);
        CHECK(test, loopwork_person_ends_after_a_no(pressed_first[index], false));
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_ASIDE);
        CHECK_EQ_STR(test, loopwork_person_ticket()->why, "a person closed it");
        CHECK_EQ_U64(test, loopwork_person_stage.runs, 1);
    }
}

static void after_a_no_a_press_at_work_is_waited_for(ctest_t *test) {
    CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_READING));
    loopstage_take_two(&loopwork_person_stage);
    loopstage_put(&loopwork_person_stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}]");
    CHECK(test, loopwork_read_settings(&loopwork_person_work));
    loopwork_person_stage.never_ends = true;
    loopwork_person_stage.run[0].state = LOOPSTAGE_PUBLISHING;
    loopwork_person_says("no");
    loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_NO);
    CHECK_EQ_U64(test, loopwork_person_stage.counts.starts, 1);
    CHECK(test, loopwork_person_has("alive.json", "waits for the run"));
}

static void a_press_out_of_an_old_journal_is_not_queued(ctest_t *test) {
    static const char journal[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"started\", \"issue\": 7, \"run\": 20}\n"
        "{\"at\": 1777636000, \"what\": \"pressed\", \"issue\": 7}\n";
    CHECK(test, loopwork_person_begin(journal));
    loopwork_person_stage.marked = true;
    loopwork_person_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_PUBLISHED};
    loopwork_person_stage.runs = 1;
    loopwork_person_rounds(LOOPWORK_PERSON_FEW);
    CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_PULL);
    CHECK_EQ_U64(test, loopwork_person_stage.counts.queues, 0);
    CHECK(test, loopwork_person_has("alive.json", "waits for a reader: pull request #1020"));
}

static void an_order_cannot_be_an_event_of_the_loop(ctest_t *test) {
    static const char *const orders[] = {"yes", "pressed", "queued", "asked_reading"};
    for (size_t index = 0; index < sizeof orders / sizeof orders[0]; index++) {
        char text[128];
        core_buf_t into;
        CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_READING));
        (void)core_buf_init(&into, text, sizeof text);
        core_buf_put_str(&into, core_str_from_cstr("{\"issue\": 7, \"what\": \""));
        core_buf_put_str(&into, core_str_from_cstr(orders[index]));
        core_buf_put_str(&into, core_str_from_cstr("\"}\n"));
        loopstage_put(&loopwork_person_stage, "orders", core_buf_cstr(&into));
        loopwork_person_rounds(1);
        CHECK(test, loopwork_person_has("alive.json", "an order cannot be read"));
        loopwork_person_rounds(LOOPWORK_PERSON_FEW);
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_READING);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.publishes + loopwork_person_stage.counts.queues, 0);
    }
}

static void a_run_that_cannot_be_asked_for_is_not_lost(ctest_t *test) {
    static const int32_t codes[] = {-9, 3, 126, 127};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK(test, loopwork_person_begin(NULL) && loopwork_person_until(LOOPBOOK_WORKS));
        loopwork_person_stage.breaks_only = "run";
        loopwork_person_stage.factory_code = codes[index];
        loopwork_person_rounds(LOOPWORK_PERSON_FEW);
        CHECK_EQ_I64(test, loopwork_person_ticket()->state, LOOPBOOK_WORKS);
        CHECK_EQ_U64(test, loopwork_person_stage.counts.starts, 1);
    }
}

CTEST_SUITE("loopwork_person", {"a_press_without_a_reader_waits_and_a_yes_queues_it", a_press_without_a_reader_waits_and_a_yes_queues_it},
            {"a_patch_that_changes_a_judge_is_not_queued_by_a_press", a_patch_that_changes_a_judge_is_not_queued_by_a_press},
            {"a_press_waits_for_the_answer_of_the_guard", a_press_waits_for_the_answer_of_the_guard},
            {"a_published_patch_is_the_one_that_was_read", a_published_patch_is_the_one_that_was_read},
            {"a_yes_for_another_patch_queues_nothing", a_yes_for_another_patch_queues_nothing},
            {"a_press_does_not_lift_a_no", a_press_does_not_lift_a_no},
            {"a_pull_request_nobody_read_ends_as_the_person_ends_it", a_pull_request_nobody_read_ends_as_the_person_ends_it},
            {"a_press_that_is_still_at_work_sets_nothing_aside", a_press_that_is_still_at_work_sets_nothing_aside},
            {"a_pull_request_ended_after_a_no_starts_no_other_try", a_pull_request_ended_after_a_no_starts_no_other_try},
            {"after_a_no_a_press_at_work_is_waited_for", after_a_no_a_press_at_work_is_waited_for},
            {"a_press_out_of_an_old_journal_is_not_queued", a_press_out_of_an_old_journal_is_not_queued},
            {"an_order_cannot_be_an_event_of_the_loop", an_order_cannot_be_an_event_of_the_loop},
            {"a_run_that_cannot_be_asked_for_is_not_lost", a_run_that_cannot_be_asked_for_is_not_lost})
