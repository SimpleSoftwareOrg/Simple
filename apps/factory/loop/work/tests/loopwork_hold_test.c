#include <string.h>

#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_HOLD_ROUNDS = 40, LOOPWORK_HOLD_ROUND_MS = 1000 };

static loopwork loopwork_hold_work;
static loopstage loopwork_hold_stage;

static bool loopwork_hold_open(void) {
    loopwork *work = &loopwork_hold_work;
    return loopwork_open(work, &loopwork_hold_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_hold_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_hold_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_hold_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_hold_stage.now += LOOPWORK_HOLD_ROUND_MS;
        loopwork_round(&loopwork_hold_work);
    }
}

static bool loopwork_hold_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_HOLD_ROUNDS && loopwork_hold_ticket()->state != state; round++) loopwork_hold_rounds(1);
    return loopwork_hold_ticket()->state == state;
}

static bool loopwork_hold_press(void) {
    if (!loopwork_hold_open() || !loopwork_hold_until(LOOPBOOK_READING)) return false;
    loopstage_say(&loopwork_hold_stage, loopwork_hold_ticket()->run, loopwork_hold_ticket()->digest, "yes");
    return loopwork_hold_until(LOOPBOOK_PRESSED);
}

static void loopwork_hold_is_not_queued(ctest_t *test) {
    loopwork_hold_rounds(4);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_PULL);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.queues, 0);
}

static void loopwork_hold_is_queued(ctest_t *test) {
    CHECK(test, loopwork_hold_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.queues, 1);
}

static void a_green_pull_request_waits_for_a_good_deploy(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_add_settings(&loopwork_hold_stage, "\"deploy\":\"deploy.yml\"");
    CHECK(test, loopwork_hold_press());
    loopwork_hold_stage.deploy = "failure";
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.deploy = "success";
    loopwork_hold_is_queued(test);
}

static void a_green_pull_request_waits_for_the_end_of_a_quiet_time(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_add_settings(&loopwork_hold_stage, "\"quiet\":[[\"2026-05-01T13:00\",\"2026-05-01T14:00\"]]");
    CHECK(test, loopwork_hold_press());
    loopwork_hold_stage.local = "2026-05-01T13:00";
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.local = "2026-05-01T13:59";
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.local = "2026-05-01T14:00";
    loopwork_hold_is_queued(test);
}

static void an_old_run_is_not_the_one_just_asked_for(ctest_t *test) {
    static const char asked[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"asked\", \"issue\": 7}\n";
    static const int64_t old[] = {4, 5};
    for (size_t index = 0; index < sizeof old / sizeof old[0]; index++) {
        loopstage_init(&loopwork_hold_stage);
        loopwork_hold_stage.marked = true;
        loopwork_hold_stage.run[0] = (loopstage_run){.run = old[index], .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_READY};
        loopwork_hold_stage.runs = 1;
        loopstage_put(&loopwork_hold_stage, "journal.jsonl", asked);
        CHECK(test, loopwork_hold_open());
        CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_ASKED);
        CHECK(test, loopwork_hold_until(LOOPBOOK_WORKS));
        CHECK_EQ_I64(test, loopwork_hold_ticket()->run, loopwork_hold_stage.run[1].run);
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
    }
}

static void a_pressed_run_keeps_its_build_output(ctest_t *test) {
    const ports_kfs_t home = simfs_port(&loopwork_hold_stage.home.files);
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stage.mounted = true;
    loopwork_hold_stage.loses_publish = true;
    CHECK(test, loopwork_hold_press());
    loopstage_put(&loopwork_hold_stage, "STOP", "a pause");
    loopwork_hold_stage.mounted = false;
    loopwork_hold_rounds(4);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_PRESSED);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.clears, 0);
    CHECK(test, loopwork_hold_stage.run[0].tree);
    loopwork_hold_stage.loses_publish = false;
    CHECK_EQ_I64(test, home.ops->remove(home.ctx, core_str_from_cstr("STOP")), PORTS_KFS_OK);
    CHECK(test, loopwork_hold_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.clears, 1);
}

static void the_guard_gets_the_list_of_the_base(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    CHECK(test, loopwork_hold_open());
    CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
    CHECK_EQ_STR(test, loopwork_hold_stage.guard_list, "base");
}

static void a_base_without_a_list_gets_the_one_of_the_settings(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stage.base_has_no_list = true;
    CHECK(test, loopwork_hold_open());
    CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
    CHECK_EQ_STR(test, loopwork_hold_stage.guard_list, "gate judge");
}

CTEST_SUITE("loopwork_hold", {"a_green_pull_request_waits_for_a_good_deploy", a_green_pull_request_waits_for_a_good_deploy},
            {"a_green_pull_request_waits_for_the_end_of_a_quiet_time", a_green_pull_request_waits_for_the_end_of_a_quiet_time},
            {"an_old_run_is_not_the_one_just_asked_for", an_old_run_is_not_the_one_just_asked_for},
            {"a_pressed_run_keeps_its_build_output", a_pressed_run_keeps_its_build_output},
            {"the_guard_gets_the_list_of_the_base", the_guard_gets_the_list_of_the_base},
            {"a_base_without_a_list_gets_the_one_of_the_settings", a_base_without_a_list_gets_the_one_of_the_settings})
