#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { ISSUE = 576, ROW = 100 };

static const int64_t hour_us = 3600000000;
static const uint8_t ready[] = {RUN_PHASE_READY};
static const uint8_t running[] = {RUN_PHASE_RUNNING};

static void t_a_start_answers_first_and_asks_for_the_brief(ctest_t *test) {
    run_answered answer;
    run_brief_wanted want;
    uint32_t len = 0;
    const unsigned char *payload;
    memset(&answer, 0, sizeof answer);
    memset(&want, 0, sizeof want);
    CHECK(test, order_bench_open());
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer));
    CHECK_EQ_U64(test, answer.answer, RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, answer.issue, ISSUE);
    payload = order_bench_sent(RUN_BRIEF_WANTED, &len);
    CHECK_EQ_U64(test, len, sizeof want);
    if (payload != NULL) memcpy(&want, payload, sizeof want);
    CHECK_EQ_U64(test, want.run_id, answer.run_id);
    CHECK_EQ_U64(test, want.task_id, answer.run_id);
    CHECK_EQ_U64(test, want.issue, ISSUE);
    CHECK_EQ_U64(test, want.wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
    CHECK_EQ_U64(test, order_bench_ledger()->used, 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
}

typedef struct started {
    run_answered answer;
    run_limits_set limits;
    run_brief_wanted want;
} started;

static bool copied(uint16_t kind, void *into, uint32_t bytes) {
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent(kind, &len);
    if (payload == NULL || len != bytes) return false;
    memcpy(into, payload, bytes);
    return true;
}

static bool keep_started(started *kept) {
    memset(kept, 0, sizeof *kept);
    return order_bench_outputs() == 3u && copied(RUN_ANSWERED, &kept->answer, sizeof kept->answer) &&
           copied(RUN_LIMITS_SET, &kept->limits, sizeof kept->limits) && copied(RUN_BRIEF_WANTED, &kept->want, sizeof kept->want);
}

static void t_the_old_and_the_new_start_are_the_same(ctest_t *test) {
    static const uint32_t walls[] = {0u, RUN_MINUTE_MS, RUN_ASKED_WALL_MAX_MS};
    started old_way;
    started new_way;
    for (uint32_t index = 0; index < sizeof walls / sizeof walls[0]; index++) {
        run_asked asked = {.call_seq = 9u, .issue = ISSUE, .wall_limit_ms = walls[index], .verb = RUN_VERB_START, .source = RUN_SOURCE_TOOL};
        run_start_asked start = {.call_seq = 9u, .issue = ISSUE, .wall_limit_ms = walls[index],
                                 .given = walls[index] > 0u ? RUN_GIVEN_WALL : 0, .source = RUN_SOURCE_TOOL};
        CHECK(test, order_bench_open() && order_bench_ask(&asked) == EVTEST_OK && keep_started(&old_way));
        CHECK(test, order_bench_open() && order_bench_start(&start) == EVTEST_OK && keep_started(&new_way));
        CHECK_EQ_MEM(test, &old_way, sizeof old_way, &new_way, sizeof new_way);
        CHECK_EQ_U64(test, new_way.limits.run_id, new_way.answer.run_id);
        CHECK_EQ_U64(test, new_way.limits.steps, RUN_STEPS_DEFAULT);
        CHECK_EQ_U64(test, new_way.limits.wall_limit_ms, new_way.want.wall_limit_ms);
    }
}

static void t_a_refused_limit_starts_nothing(ctest_t *test) {
    run_start_asked start = {.issue = ISSUE, .steps = RUN_STEPS_MAX + 1, .given = RUN_GIVEN_STEPS, .source = RUN_SOURCE_SCREEN};
    run_answered answer = {.answer = 0};
    CHECK(test, order_bench_open());
    CHECK_EQ_I64(test, order_bench_start(&start), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK(test, copied(RUN_ANSWERED, &answer, sizeof answer));
    CHECK_EQ_U64(test, answer.answer, RUN_ANSWER_BAD_LIMIT);
    CHECK_EQ_U64(test, answer.verb, RUN_VERB_START);
    CHECK_EQ_U64(test, order_bench_ledger()->used, 0u);
}

static void t_the_second_start_is_busy(ctest_t *test) {
    run_answered answer;
    uint64_t first;
    memset(&answer, 0, sizeof answer);
    CHECK(test, order_bench_open());
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer));
    first = answer.run_id;
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE + 1), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer));
    CHECK_EQ_U64(test, answer.answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, answer.run_id, first);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->used, 1u);
}

static void t_a_publish_carries_the_row_and_the_title(ctest_t *test) {
    run_publish_wanted want;
    uint32_t len = 0;
    const unsigned char *payload;
    memset(&want, 0, sizeof want);
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(ready, 1u) && order_bench_listed("1\tA title\n"));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_PUBLISH, 0, 0), EVTEST_OK);
    payload = order_bench_sent(RUN_PUBLISH_WANTED, &len);
    CHECK_EQ_U64(test, len, RUN_PUBLISH_WANTED_BYTES + 7u);
    if (payload == NULL) return;
    memcpy(&want, payload, sizeof want);
    CHECK_EQ_MEM(test, payload + sizeof want, len - sizeof want, "A title", 7u);
    CHECK_EQ_U64(test, want.run_id, ROW);
    CHECK_EQ_U64(test, want.patch_bytes, 9u);
    CHECK_EQ_U64(test, want.has_report, 1u);
    CHECK_EQ_I64(test, want.patch[0], 'p');
    CHECK_EQ_I64(test, want.report[31], 'r');
    CHECK_EQ_I64(test, want.base[39], 'b');
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].phase, RUN_PHASE_PUBLISHING);
}

static void t_an_unlisted_issue_has_no_title(ctest_t *test) {
    uint32_t len = 0;
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(ready, 1u) && order_bench_listed("12\tOther\n"));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_PUBLISH, ROW, 0), EVTEST_OK);
    CHECK(test, order_bench_sent(RUN_PUBLISH_WANTED, &len) != NULL);
    CHECK_EQ_U64(test, len, RUN_PUBLISH_WANTED_BYTES);
}

static void t_the_title_at_start_wins_over_the_list(ctest_t *test) {
    uint32_t len = 0;
    const unsigned char *payload;
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(ready, 1u) && order_bench_listed("1\tRenamed since\n") && order_bench_titled("At start"));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_PUBLISH, ROW, 0), EVTEST_OK);
    payload = order_bench_sent(RUN_PUBLISH_WANTED, &len);
    CHECK(test, payload != NULL && len >= RUN_PUBLISH_WANTED_BYTES);
    if (payload == NULL || len < RUN_PUBLISH_WANTED_BYTES) return;
    CHECK_EQ_MEM(test, payload + RUN_PUBLISH_WANTED_BYTES, len - RUN_PUBLISH_WANTED_BYTES, "At start", 8u);
}

static void t_stop_discard_and_issues_send_one_event(ctest_t *test) {
    run_container_stop stop = {.run_id = 0};
    uint32_t len = 0;
    const unsigned char *payload;
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(running, 1u));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_STOP, 0, 0), EVTEST_OK);
    payload = order_bench_sent(RUN_CONTAINER_STOP, &len);
    if (payload != NULL) memcpy(&stop, payload, sizeof stop);
    CHECK_EQ_U64(test, stop.run_id, ROW);
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_DISCARD, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK(test, order_bench_rows(ready, 1u));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_DISCARD, 0, 0), EVTEST_OK);
    CHECK(test, order_bench_sent(RUN_DISCARD_WANTED, &len) != NULL);
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_ISSUES, 0, 0), EVTEST_OK);
    CHECK(test, order_bench_sent(RUN_ISSUES_WANTED, &len) != NULL);
}

static bool pressed(uint8_t verb, uint64_t run_id, uint8_t want) {
    run_asked asked = {.run_id = run_id, .verb = verb, .source = RUN_SOURCE_SCREEN};
    run_answered answer = {.answer = 0};
    uint32_t len = 0;
    const unsigned char *payload = order_bench_ask(&asked) == EVTEST_OK ? order_bench_sent(RUN_ANSWERED, &len) : NULL;
    if (payload == NULL || len != sizeof answer) return false;
    memcpy(&answer, payload, sizeof answer);
    return answer.answer == want && answer.source == RUN_SOURCE_SCREEN;
}

static void t_a_run_started_after_the_drawing_is_never_hit(ctest_t *test) {
    static const uint8_t two[] = {RUN_PHASE_READY, RUN_PHASE_RUNNING};
    run_discard_wanted discard = {.run_id = 0};
    uint32_t len = 0;
    const unsigned char *payload;
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(two, 2u));
    CHECK(test, pressed(RUN_VERB_STOP, ROW, RUN_ANSWER_WRONG_STATE));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK(test, pressed(RUN_VERB_STOP, 0, RUN_ANSWER_UNKNOWN_RUN));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[1].phase, RUN_PHASE_RUNNING);
    CHECK(test, order_bench_opened(0, 2u, 0) && pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_TAKEN));
    payload = order_bench_sent(RUN_DISCARD_WANTED, &len);
    if (payload != NULL) memcpy(&discard, payload, sizeof discard);
    CHECK_EQ_U64(test, discard.run_id, ROW);
}

static bool publish_after(uint32_t row, uint32_t read, uint8_t want) {
    return order_bench_opened(row, 2u, read) && pressed(RUN_VERB_PUBLISH, ROW, want);
}

static void t_the_page_publishes_only_what_was_opened(ctest_t *test) {
    static const uint8_t two[] = {RUN_PHASE_READY, RUN_PHASE_READY};
    uint32_t len = 0;
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(two, 2u));
    CHECK(test, pressed(RUN_VERB_PUBLISH, ROW, RUN_ANSWER_UNREAD));
    CHECK(test, publish_after(0, 0, RUN_ANSWER_UNREAD));
    CHECK(test, publish_after(0, 1u, RUN_ANSWER_UNREAD));
    CHECK(test, publish_after(1u, 2u, RUN_ANSWER_UNREAD));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].phase, RUN_PHASE_READY);
    CHECK(test, publish_after(0, 2u, RUN_ANSWER_TAKEN));
    CHECK(test, order_bench_sent(RUN_PUBLISH_WANTED, &len) != NULL);
}

static void t_a_second_press_on_the_place_of_a_discard_takes_no_other_patch(ctest_t *test) {
    static const uint8_t three[] = {RUN_PHASE_READY, RUN_PHASE_READY, RUN_PHASE_READY};
    uint32_t len = 0;
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(three, 3u));
    CHECK(test, pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_UNREAD));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK(test, order_bench_opened(0, 2u, 0));
    CHECK(test, pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_TAKEN));
    CHECK(test, order_bench_sent(RUN_DISCARD_WANTED, &len) != NULL);
    CHECK(test, pressed(RUN_VERB_DISCARD, 2u * ROW, RUN_ANSWER_UNREAD) && pressed(RUN_VERB_DISCARD, 3u * ROW, RUN_ANSWER_UNREAD));
    CHECK_EQ_U64(test, order_bench_ledger()->rows[1].phase, RUN_PHASE_READY);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[2].phase, RUN_PHASE_READY);
}

static void t_a_run_without_a_patch_to_publish_is_discarded_at_once(ctest_t *test) {
    static const uint8_t ended[] = {RUN_PHASE_FAILED, RUN_PHASE_READY};
    run_answered answer = {.answer = 0};
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(ended, 2u));
    CHECK(test, pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_TAKEN));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_DISCARD, 2u * ROW, 0), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN);
}

static void t_a_cut_off_run_is_discarded_only_after_a_look(ctest_t *test) {
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(ready, 1u));
    CHECK(test, order_bench_cut_off(0));
    CHECK(test, pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_UNREAD));
    CHECK(test, order_bench_opened(0, 2u, 0));
    CHECK(test, pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_TAKEN));
}

static bool pressed_after(int64_t wait_us, uint8_t verb, uint32_t parts, uint8_t want) {
    bool done;
    if (!order_bench_open() || !order_bench_rows(ready, 1u) || !order_bench_opened(0, parts, parts)) return false;
    order_bench_every(wait_us);
    done = pressed(verb, ROW, want);
    return done && order_bench_outputs() == (want == RUN_ANSWER_TAKEN ? 2u : 1u);
}

static void t_a_press_right_after_the_page_opened_is_refused(ctest_t *test) {
    static const uint8_t verbs[] = {RUN_VERB_PUBLISH, RUN_VERB_DISCARD};
    for (uint32_t index = 0; index < sizeof verbs; index++) {
        for (uint32_t parts = 1; parts <= 3u; parts += 2u) {
            CHECK(test, pressed_after(0, verbs[index], parts, RUN_ANSWER_UNREAD));
            CHECK(test, pressed_after(RUN_SCREEN_LOOK_US - 1000, verbs[index], parts, RUN_ANSWER_UNREAD));
            CHECK(test, pressed_after(RUN_SCREEN_LOOK_US - 1, verbs[index], parts, RUN_ANSWER_UNREAD));
            CHECK(test, pressed_after(RUN_SCREEN_LOOK_US, verbs[index], parts, RUN_ANSWER_TAKEN));
            CHECK(test, pressed_after(-1, verbs[index], parts, RUN_ANSWER_TAKEN));
            CHECK(test, pressed_after(-hour_us, verbs[index], parts, RUN_ANSWER_TAKEN));
        }
    }
}

static bool pressed_at(int64_t now_us, uint8_t verb, uint8_t want) {
    if (!order_bench_open() || !order_bench_rows(ready, 1u) || !order_bench_opened(0, 1u, 1u)) return false;
    order_bench_at(now_us);
    return pressed(verb, ROW, want);
}

static void t_without_a_time_nothing_goes_out_for_good(ctest_t *test) {
    static const uint8_t verbs[] = {RUN_VERB_PUBLISH, RUN_VERB_DISCARD};
    for (uint32_t index = 0; index < sizeof verbs; index++) {
        CHECK(test, pressed_at(0, verbs[index], RUN_ANSWER_UNREAD));
        CHECK(test, pressed_at(-1, verbs[index], RUN_ANSWER_UNREAD));
        CHECK(test, pressed_at(INT64_MIN, verbs[index], RUN_ANSWER_UNREAD));
        CHECK(test, pressed_at(1, verbs[index], RUN_ANSWER_TAKEN));
    }
}

static bool tool_after(int64_t wait_us, uint8_t verb) {
    run_answered answer = {.answer = 0};
    if (!order_bench_open() || !order_bench_rows(ready, 1u) || !order_bench_opened(0, 1u, 1u)) return false;
    order_bench_every(wait_us);
    if (order_bench_verb(verb, ROW, 0) != EVTEST_OK) return false;
    return order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN;
}

static void t_the_look_is_asked_only_of_a_press_on_a_patch(ctest_t *test) {
    static const uint8_t failed[] = {RUN_PHASE_FAILED};
    CHECK(test, tool_after(0, RUN_VERB_PUBLISH));
    CHECK(test, tool_after(0, RUN_VERB_DISCARD));
    CHECK(test, order_bench_open() && order_bench_rows(failed, 1u));
    order_bench_every(0);
    CHECK(test, pressed(RUN_VERB_DISCARD, ROW, RUN_ANSWER_TAKEN));
}

static void t_the_tool_publishes_without_the_page(ctest_t *test) {
    run_answered answer = {.answer = 0};
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(ready, 1u) && order_bench_opened(0, 2u, 0));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_PUBLISH, ROW, 0), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN);
}

static void t_the_step_over_the_limit_stops_its_own_run_once(ctest_t *test) {
    static const uint8_t two[] = {RUN_PHASE_RUNNING, RUN_PHASE_RUNNING};
    run_limits_reached reached = {.run_id = 0};
    run_container_stop stop = {.run_id = 0};
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(two, 2u) && order_bench_limited(0, 9u) && order_bench_limited(1, 12u));
    CHECK_EQ_I64(test, order_bench_read(ROW, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 0u);
    CHECK_EQ_I64(test, order_bench_read(ROW + ROW, 12u), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 0u);
    CHECK_EQ_I64(test, order_bench_read(ROW, 11u), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 2u);
    CHECK(test, copied(RUN_LIMITS_REACHED, &reached, sizeof reached) && copied(RUN_CONTAINER_STOP, &stop, sizeof stop));
    CHECK_EQ_U64(test, reached.run_id, ROW);
    CHECK_EQ_U64(test, reached.most, 9u);
    CHECK_EQ_U64(test, reached.limit, RUN_LIMIT_STEPS);
    CHECK_EQ_U64(test, stop.run_id, ROW);
    CHECK_EQ_I64(test, order_bench_read(ROW, 12u), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 0u);
}

static void t_a_run_without_a_step_limit_goes_on(ctest_t *test) {
    CHECK(test, order_bench_open());
    CHECK(test, order_bench_rows(running, 1u));
    CHECK_EQ_I64(test, order_bench_read(ROW, UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 0u);
    CHECK_EQ_I64(test, order_bench_read(ROW + 1u, UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, order_bench_outputs(), 0u);
}

CTEST_SUITE("run_order",
            {"without_a_time_nothing_goes_out_for_good", t_without_a_time_nothing_goes_out_for_good},
            {"a_second_press_on_the_place_of_a_discard_takes_no_other_patch", t_a_second_press_on_the_place_of_a_discard_takes_no_other_patch},
            {"a_run_without_a_patch_to_publish_is_discarded_at_once", t_a_run_without_a_patch_to_publish_is_discarded_at_once},
            {"the_page_publishes_only_what_was_opened", t_the_page_publishes_only_what_was_opened},
            {"a_cut_off_run_is_discarded_only_after_a_look", t_a_cut_off_run_is_discarded_only_after_a_look},
            {"a_press_right_after_the_page_opened_is_refused", t_a_press_right_after_the_page_opened_is_refused},
            {"the_look_is_asked_only_of_a_press_on_a_patch", t_the_look_is_asked_only_of_a_press_on_a_patch},
            {"the_tool_publishes_without_the_page", t_the_tool_publishes_without_the_page},
            {"the_step_over_the_limit_stops_its_own_run_once", t_the_step_over_the_limit_stops_its_own_run_once},
            {"a_run_without_a_step_limit_goes_on", t_a_run_without_a_step_limit_goes_on},
            {"the_old_and_the_new_start_are_the_same", t_the_old_and_the_new_start_are_the_same},
            {"a_refused_limit_starts_nothing", t_a_refused_limit_starts_nothing},
            {"a_start_answers_first_and_asks_for_the_brief", t_a_start_answers_first_and_asks_for_the_brief},
            {"the_second_start_is_busy", t_the_second_start_is_busy},
            {"a_publish_carries_the_row_and_the_title", t_a_publish_carries_the_row_and_the_title},
            {"an_unlisted_issue_has_no_title", t_an_unlisted_issue_has_no_title},
            {"the_title_at_start_wins_over_the_list", t_the_title_at_start_wins_over_the_list},
            {"stop_discard_and_issues_send_one_event", t_stop_discard_and_issues_send_one_event},
            {"a_run_started_after_the_drawing_is_never_hit", t_a_run_started_after_the_drawing_is_never_hit})
