#include <string.h>

#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_HANG_ROUNDS = 20,
    LOOPWORK_HANG_FEW = 4,
    LOOPWORK_HANG_ROUND_MS = 1000,
    LOOPWORK_HANG_MINUTE_MS = 60000,
    LOOPWORK_HANG_MINUTES = 19,
    LOOPWORK_HANG_LOOK_MS = 20000,
    LOOPWORK_HANG_LOOKS = 57
};

static loopwork loopwork_hang_work;
static loopstage loopwork_hang_stage;

static void loopwork_hang_rounds(uint32_t rounds, int64_t milliseconds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_hang_stage.now += milliseconds;
        loopwork_round(&loopwork_hang_work);
    }
}

static bool loopwork_hang_begin(bool two) {
    loopwork *work = &loopwork_hang_work;
    loopstage_init(&loopwork_hang_stage);
    if (two) loopstage_take_two(&loopwork_hang_stage);
    loopwork_hang_stage.never_ends = two;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    memset(work->stuck_ms, 0, sizeof work->stuck_ms);
    memset(work->said_stuck, 0, sizeof work->said_stuck);
    return loopwork_open(work, &loopwork_hang_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static bool loopwork_hang_until(loopbook_state state) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_hang_work.book, LOOPSTAGE_ISSUE);
    for (uint32_t round = 0; round < LOOPWORK_HANG_ROUNDS && (ticket == NULL || ticket->state != state); round++) {
        loopwork_hang_rounds(1, LOOPWORK_HANG_ROUND_MS);
        ticket = loopbook_find(&loopwork_hang_work.book, LOOPSTAGE_ISSUE);
    }
    return ticket != NULL && ticket->state == state;
}

static uint32_t loopwork_hang_count(const char *file, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_hang_stage.home.files);
    uint32_t count = 0;
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr(file), (ports_room_t){text, sizeof text - 1u}, &length) != PORTS_KFS_OK) return 0;
    text[length] = '\0';
    for (const char *place = strstr(text, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

static void a_ticket_that_does_not_go_on_is_said_once(ctest_t *test) {
    CHECK(test, loopwork_hang_begin(false) && loopwork_hang_until(LOOPBOOK_READING));
    loopwork_hang_stage.breaks_only = "run";
    loopwork_hang_stage.factory_code = 1;
    loopwork_hang_rounds(LOOPWORK_HANG_MINUTES, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7"), 0);
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7: the factory does not know the run"), 1);
    loopwork_hang_stage.factory_code = 0;
    loopwork_hang_rounds(1, LOOPWORK_HANG_MINUTE_MS);
    loopwork_hang_stage.factory_code = 1;
    loopwork_hang_rounds(LOOPWORK_HANG_MINUTES, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7"), 1);
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7"), 2);
}

static void a_run_without_its_patch_is_said_in_the_state(ctest_t *test) {
    CHECK(test, loopwork_hang_begin(false) && loopwork_hang_until(LOOPBOOK_WORKS));
    loopwork_hang_stage.guard_code = 126;
    loopwork_hang_rounds(LOOPWORK_HANG_MINUTES + LOOPWORK_HANG_FEW, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "\"state\":\"hangs: #7\""), 1);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7"), 1);
    loopwork_hang_stage.guard_code = 0;
    loopwork_hang_rounds(1, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "hangs"), 0);
}

static void a_guard_without_an_answer_after_green_checks_goes_to_a_person(ctest_t *test) {
    CHECK(test, loopwork_hang_begin(false));
    loopstage_add_settings(&loopwork_hang_stage, "\"check_image\":\"box\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7");
    CHECK(test, loopwork_read_settings(&loopwork_hang_work) && loopwork_hang_until(LOOPBOOK_WORKS));
    loopwork_hang_stage.places = 0;
    loopwork_hang_stage.guard_code = 1;
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_ROUND_MS);
    loopwork_hang_stage.check_box = "exited:Exited (0) 2 seconds ago";
    loopwork_hang_stage.check_said = "CHECKS GREEN: 3\n";
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_ROUND_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "#7: the change cannot be looked at: guard gives no answer"), 1);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7"), 0);
    loopwork_hang_rounds(LOOPWORK_HANG_MINUTES + LOOPWORK_HANG_FEW, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7: the change cannot be looked at: guard gives no answer"), 1);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "\"state\":\"hangs: #7\""), 1);
    CHECK_EQ_U64(test, loopwork_hang_stage.counts.checks, 1);
    loopwork_hang_stage.guard_code = 0;
    loopwork_hang_rounds(1, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_I64(test, loopbook_find(&loopwork_hang_work.book, LOOPSTAGE_ISSUE)->state, LOOPBOOK_READING);
}

static void a_ticket_that_cannot_be_read_stops_no_other(ctest_t *test) {
    CHECK(test, loopwork_hang_begin(true));
    loopwork_hang_stage.issue_body = "## Done when\\n- [ ] it works\\n";
    loopwork_hang_stage.lost_issue = "7";
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_ROUND_MS);
    CHECK(test, loopbook_find(&loopwork_hang_work.book, LOOPSTAGE_ISSUE + 1) != NULL);
    CHECK_EQ_U64(test, loopwork_hang_stage.counts.starts, 1);
    loopwork_hang_stage.lost_issue = NULL;
    loopwork_hang_stage.marked = false;
    loopwork_hang_rounds(2, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_stage.counts.starts, 2);
}

static void a_run_whose_ticket_cannot_be_read_stops_no_start(ctest_t *test) {
    CHECK(test, loopwork_hang_begin(true));
    loopwork_hang_stage.places = 1;
    CHECK(test, loopwork_hang_until(LOOPBOOK_WORKS));
    loopwork_hang_stage.lost_issue = "7";
    loopwork_hang_stage.places = 2;
    memset(loopwork_hang_work.wait, 0, sizeof loopwork_hang_work.wait);
    loopwork_hang_rounds(1, LOOPWORK_HANG_ROUND_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "the files are not known of #7"), 1);
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_U64(test, loopwork_hang_stage.counts.starts, 2);
}

static bool loopwork_hang_with(const char *settings, loopbook_state state) {
    if (!loopwork_hang_begin(false)) return false;
    loopwork_hang_stage.local = "2026-05-01T13:00";
    loopstage_add_settings(&loopwork_hang_stage, settings);
    if (!loopwork_read_settings(&loopwork_hang_work) || !loopwork_hang_until(LOOPBOOK_READING)) return false;
    loopstage_say(&loopwork_hang_stage, LOOPSTAGE_FIRST_RUN, loopbook_find(&loopwork_hang_work.book, LOOPSTAGE_ISSUE)->digest, "yes");
    return loopwork_hang_until(state);
}

static void a_look_that_rests_does_not_begin_the_time_again(ctest_t *test) {
    CHECK(test, loopwork_hang_with("\"pull_pause\":60,\"deploy\":\"deploy.yml\"", LOOPBOOK_PULL));
    loopwork_hang_stage.deploy = "failure";
    loopwork_hang_rounds(LOOPWORK_HANG_LOOKS, LOOPWORK_HANG_LOOK_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7"), 0);
    loopwork_hang_rounds(LOOPWORK_HANG_LOOKS, LOOPWORK_HANG_LOOK_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG #7: waits to land"), 1);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "\"state\":\"hangs: #7\""), 1);
    loopwork_hang_stage.deploy = "success";
    loopwork_hang_rounds(LOOPWORK_HANG_FEW, LOOPWORK_HANG_LOOK_MS);
    CHECK_EQ_U64(test, loopwork_hang_count("alive.json", "hangs"), 0);
}

static void a_quiet_time_is_no_hang(ctest_t *test) {
    CHECK(test, loopwork_hang_with("\"quiet\":[[\"2026-05-01T13:00\",\"2026-05-01T14:00\"]]", LOOPBOOK_YES));
    loopwork_hang_rounds(2 * LOOPWORK_HANG_MINUTES, LOOPWORK_HANG_MINUTE_MS);
    CHECK_EQ_I64(test, loopbook_find(&loopwork_hang_work.book, LOOPSTAGE_ISSUE)->state, LOOPBOOK_YES);
    CHECK_EQ_U64(test, loopwork_hang_count("asks.log", "HANG"), 0);
}

CTEST_SUITE("loopwork_hang", {"a_ticket_that_does_not_go_on_is_said_once", a_ticket_that_does_not_go_on_is_said_once},
            {"a_run_without_its_patch_is_said_in_the_state", a_run_without_its_patch_is_said_in_the_state},
            {"a_guard_without_an_answer_after_green_checks_goes_to_a_person",
             a_guard_without_an_answer_after_green_checks_goes_to_a_person},
            {"a_ticket_that_cannot_be_read_stops_no_other", a_ticket_that_cannot_be_read_stops_no_other},
            {"a_look_that_rests_does_not_begin_the_time_again", a_look_that_rests_does_not_begin_the_time_again},
            {"a_quiet_time_is_no_hang", a_quiet_time_is_no_hang},
            {"a_run_whose_ticket_cannot_be_read_stops_no_start", a_run_whose_ticket_cannot_be_read_stops_no_start})
