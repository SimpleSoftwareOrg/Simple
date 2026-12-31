#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

static publications_emitted emitted_buf;

static publications_reason check_move(uint8_t from_state, uint8_t to_state, uint8_t actor, uint8_t extra) {
    publications_transition step = {.from_state = from_state, .to_state = to_state, .actor = actor,
                                    .mode = extra, .retryable = extra, .confirmed = extra};
    return publications_check_transition(&step);
}

static void test_every_reason_maps_to_one_plain_sentence(ctest_t *test) {
    CHECK_EQ_STR(test, publications_reason_text(PUB_REASON_OK), "");
    for (uint32_t code = 1; code < PUB_REASON_COUNT; code++) {
        const char *text = publications_reason_text((publications_reason)code);
        CHECK(test, text != NULL && strlen(text) > 5u);
    }
    CHECK_EQ_STR(test, publications_reason_text((publications_reason)99), "unknown publication refusal");
}

static void test_from_due_allowed_and_refused_transitions(ctest_t *test) {
    CHECK_EQ_I64(test, check_move(1, 2, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(1, 2, 3, 3), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(1, 2, 1, 2), PUB_REASON_MANUAL_MODE);
    CHECK_EQ_I64(test, check_move(1, 2, 2, 1), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(1, 6, 1, 2), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(1, 6, 1, 1), PUB_REASON_NOT_MANUAL);
    CHECK_EQ_I64(test, check_move(1, 6, 2, 2), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(1, 6, 3, 2), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(1, 4, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(1, 4, 2, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(1, 4, 3, 1), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(1, 1, 1, 1), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(1, 3, 1, 1), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(1, 5, 1, 1), PUB_REASON_BAD_TRANSITION);
}

static void test_from_in_flight_allowed_and_refused_transitions(ctest_t *test) {
    CHECK_EQ_I64(test, check_move(2, 3, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 3, 3, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 3, 2, 1), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(2, 4, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 4, 3, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 4, 2, 1), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(2, 5, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 5, 3, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 5, 2, 1), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(2, 1, 1, 1), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(2, 2, 1, 1), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(2, 6, 1, 1), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(2, 6, 1, 2), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(2, 6, 1, 3), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(2, 6, 2, 3), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(2, 1, 3, 1), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(2, 6, 3, 1), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(2, 6, 3, 3), PUB_REASON_WORKER_FORBIDDEN);
}

static void test_live_cannot_leave_live_for_any_other_state(ctest_t *test) {
    for (uint8_t actor = 1; actor <= 3; actor++) {
        CHECK_EQ_I64(test, check_move(3, 1, actor, 1), actor == 3 ? PUB_REASON_WORKER_FORBIDDEN : PUB_REASON_LIVE_TERMINAL);
        CHECK_EQ_I64(test, check_move(3, 2, actor, 1), PUB_REASON_LIVE_TERMINAL);
        CHECK_EQ_I64(test, check_move(3, 4, actor, 1), PUB_REASON_LIVE_TERMINAL);
        CHECK_EQ_I64(test, check_move(3, 5, actor, 1), PUB_REASON_LIVE_TERMINAL);
        CHECK_EQ_I64(test, check_move(3, 6, actor, 1), actor == 3 ? PUB_REASON_WORKER_FORBIDDEN : PUB_REASON_LIVE_TERMINAL);
    }
    CHECK_EQ_I64(test, check_move(3, 3, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(3, 3, 1, 0), PUB_REASON_NOT_CONFIRMED);
    CHECK_EQ_I64(test, check_move(3, 3, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(3, 3, 3, 1), PUB_REASON_BAD_ACTOR);
}

static void test_from_failed_allowed_and_refused_transitions(ctest_t *test) {
    CHECK_EQ_I64(test, check_move(4, 1, 1, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(4, 1, 1, 0), PUB_REASON_NOT_RETRYABLE);
    CHECK_EQ_I64(test, check_move(4, 1, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(4, 1, 2, 1), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(4, 1, 3, 1), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(4, 6, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(4, 6, 1, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(4, 6, 3, 0), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(4, 2, 1, 0), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(4, 3, 1, 0), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(4, 4, 1, 0), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(4, 5, 1, 0), PUB_REASON_BAD_TRANSITION);
}

static void test_unknown_moves_only_by_read_back_escalation_or_person(ctest_t *test) {
    CHECK_EQ_I64(test, check_move(5, 3, 1, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(5, 3, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(5, 3, 3, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(5, 4, 1, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(5, 4, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(5, 4, 3, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(5, 6, 1, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(5, 6, 2, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(5, 6, 3, 0), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(5, 1, 1, 0), PUB_REASON_UNKNOWN_LOCKED);
    CHECK_EQ_I64(test, check_move(5, 1, 2, 0), PUB_REASON_UNKNOWN_LOCKED);
    CHECK_EQ_I64(test, check_move(5, 1, 3, 0), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(5, 2, 1, 0), PUB_REASON_UNKNOWN_LOCKED);
    CHECK_EQ_I64(test, check_move(5, 5, 1, 0), PUB_REASON_UNKNOWN_LOCKED);
}

static void test_from_waits_person_is_person_only(ctest_t *test) {
    CHECK_EQ_I64(test, check_move(6, 3, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(6, 3, 1, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(6, 3, 3, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(6, 4, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(6, 4, 1, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(6, 4, 3, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(6, 1, 2, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, check_move(6, 1, 1, 0), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, check_move(6, 1, 3, 0), PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, check_move(6, 2, 2, 0), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(6, 5, 2, 0), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, check_move(6, 6, 2, 0), PUB_REASON_BAD_TRANSITION);
}

static void test_worker_can_never_cause_due_or_waits_person(ctest_t *test) {
    for (uint8_t from_state = 0; from_state <= 6; from_state++) {
        CHECK_EQ_I64(test, check_move(from_state, 1, 3, 1), PUB_REASON_WORKER_FORBIDDEN);
        CHECK_EQ_I64(test, check_move(from_state, 6, 3, 2), PUB_REASON_WORKER_FORBIDDEN);
    }
}

static void test_apply_checks_unknown_lock_and_channel_mismatch(ctest_t *test) {
    editorial_pub_due due = bench_make_due(11, 1, 3, EDITORIAL_MODE_API);
    editorial_pub_in_flight flight = {.attempt = 1, .channel = 3, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM};
    publications_move system = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_UNKNOWN_STATE, 0));
    memcpy(flight.pub_id, due.pub_id, 16u);
    CHECK_EQ_I64(test, publications_apply_in_flight(publications_bench_book(), &system, &flight, &emitted_buf),
                 PUB_REASON_UNKNOWN_LOCKED);
    CHECK_EQ_U64(test, emitted_buf.kind, EDITORIAL_REJECTED);
    flight.channel = 4;
    CHECK_EQ_I64(test, publications_apply_in_flight(publications_bench_book(), &system, &flight, &emitted_buf),
                 PUB_REASON_CHANNEL_MISMATCH);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &system, &due, &emitted_buf),
                 PUB_REASON_UNKNOWN_LOCKED);
}

static void test_apply_failed_retryable_rule_and_live_guard(ctest_t *test) {
    editorial_pub_due non_retry = bench_make_due(12, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_due retryable = bench_make_due(13, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_due live_due = bench_make_due(14, 1, 1, EDITORIAL_MODE_API);
    publications_move system = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    publications_move person = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&non_retry, EDITORIAL_PUB_FAILED_STATE, 0));
    CHECK(test, bench_seed_to_state(&retryable, EDITORIAL_PUB_FAILED_STATE, 1));
    CHECK(test, bench_seed_to_state(&live_due, EDITORIAL_PUB_LIVE_STATE, 0));
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &system, &non_retry, &emitted_buf),
                 PUB_REASON_NOT_RETRYABLE);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &person, &non_retry, &emitted_buf), PUB_REASON_OK);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &system, &retryable, &emitted_buf), PUB_REASON_OK);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &system, &live_due, &emitted_buf),
                 PUB_REASON_LIVE_TERMINAL);
}

static void test_apply_live_and_failed_enforce_tail_bounds_and_overflow(ctest_t *test) {
    editorial_pub_due due = bench_make_due(15, 1, 2, EDITORIAL_MODE_API);
    editorial_pub_live live = {.channel = 2, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .remote_id_bytes = 128, .url_bytes = 512};
    editorial_pub_failed failed = {.channel = 2, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .error_bytes = 513};
    publications_live_input live_in = {.event = &live, .remote_id = {.len = UINT32_MAX}, .url = {.len = 1}};
    publications_failed_input fail_in = {.event = &failed, .error = {.len = 513}};
    publications_move system = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(live.pub_id, due.pub_id, 16u);
    memcpy(failed.pub_id, due.pub_id, 16u);
    CHECK_EQ_I64(test, publications_apply_live(publications_bench_book(), &system, &live_in, &emitted_buf), PUB_REASON_BAD_ARG);
    live_in.remote_id.bytes = (const unsigned char *)"a";
    live_in.url.bytes = (const unsigned char *)"b";
    CHECK_EQ_I64(test, publications_apply_live(publications_bench_book(), &system, &live_in, &emitted_buf), PUB_REASON_TOO_LONG);
    fail_in.error.bytes = (const unsigned char *)"x";
    CHECK_EQ_I64(test, publications_apply_failed(publications_bench_book(), &system, &fail_in, &emitted_buf), PUB_REASON_TOO_LONG);
}

static void test_apply_rejects_null_and_bad_actor(ctest_t *test) {
    publications_move bad_move = {.time_us = 1000, .actor = 9};
    editorial_pub_due due = bench_make_due(16, 1, 1, EDITORIAL_MODE_API);
    CHECK(test, publications_bench_open());
    CHECK_EQ_I64(test, publications_apply_due(NULL, &bad_move, &due, &emitted_buf), PUB_REASON_BAD_ARG);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &bad_move, &due, &emitted_buf), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_I64(test, publications_apply_unknown(publications_bench_book(), &bad_move, NULL, &emitted_buf), PUB_REASON_BAD_ARG);
    CHECK_EQ_I64(test, publications_apply_waits_person(publications_bench_book(), &bad_move, NULL, &emitted_buf), PUB_REASON_BAD_ARG);
    CHECK_EQ_I64(test, publications_catalog_reason(PUB_REASON_FULL), EDITORIAL_REJECTED_FULL);
    CHECK_EQ_I64(test, publications_catalog_reason(PUB_REASON_BAD_CHANNEL), EDITORIAL_REJECTED_BAD_CHANNEL);
    CHECK_EQ_I64(test, publications_catalog_reason(PUB_REASON_TOO_LONG), EDITORIAL_REJECTED_TOO_LONG);
    CHECK_EQ_I64(test, publications_catalog_reason(PUB_REASON_BAD_KEY), EDITORIAL_REJECTED_BAD_RULE);
    CHECK_EQ_I64(test, publications_catalog_reason(PUB_REASON_UNKNOWN_LOCKED), EDITORIAL_REJECTED_BAD_TRANSITION);
}

static void test_from_due_desk_content_wait_reason_only(ctest_t *test) {
    publications_transition step = {.from_state = 1, .to_state = 6, .actor = 1, .mode = 3, .reason = 5};
    CHECK_EQ_I64(test, publications_check_transition(&step), PUB_REASON_OK);
    step.reason = 1;
    CHECK_EQ_I64(test, publications_check_transition(&step), PUB_REASON_NOT_MANUAL);
    step.reason = 5;
    step.mode = 1;
    CHECK_EQ_I64(test, publications_check_transition(&step), PUB_REASON_NOT_MANUAL);
    step.mode = 3;
    step.actor = 2;
    CHECK_EQ_I64(test, publications_check_transition(&step), PUB_REASON_BAD_ACTOR);
    step.actor = 3;
    CHECK_EQ_I64(test, publications_check_transition(&step), PUB_REASON_WORKER_FORBIDDEN);
}

static publications_reason live_after_a_failure(ctest_t *test, uint32_t num, uint8_t mode, int64_t due_utc) {
    editorial_pub_due due = bench_make_due(num, 1, 1, mode);
    editorial_pub_live live = {.channel = 1, .actor = EDITORIAL_PUB_ACTOR_PERSON, .live_utc = 1800000000};
    publications_live_input input = {.event = &live};
    publications_move person = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    due.due_utc = due_utc;
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_FAILED_STATE, 0));
    memcpy(live.pub_id, due.pub_id, sizeof live.pub_id);
    return publications_apply_live(publications_bench_book(), &person, &input, &emitted_buf);
}

static void test_a_person_makes_only_a_failed_change_live(ctest_t *test) {
    CHECK(test, publications_bench_open());
    CHECK_EQ_I64(test, live_after_a_failure(test, 21, EDITORIAL_MODE_API, 0), PUB_REASON_OK);
    CHECK_EQ_I64(test, live_after_a_failure(test, 22, EDITORIAL_MODE_API, 1800000000), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, live_after_a_failure(test, 23, EDITORIAL_MODE_DESK, 0), PUB_REASON_BAD_TRANSITION);
    CHECK_EQ_I64(test, live_after_a_failure(test, 24, EDITORIAL_MODE_MANUAL, 0), PUB_REASON_BAD_TRANSITION);
}

CTEST_SUITE("publications_transition",
            {"a_person_makes_only_a_failed_change_live", test_a_person_makes_only_a_failed_change_live},
            {"every_reason_maps_to_one_plain_sentence", test_every_reason_maps_to_one_plain_sentence},
            {"from_due_allowed_and_refused_transitions", test_from_due_allowed_and_refused_transitions},
            {"from_due_desk_content_wait_reason_only", test_from_due_desk_content_wait_reason_only},
            {"from_in_flight_allowed_and_refused_transitions", test_from_in_flight_allowed_and_refused_transitions},
            {"live_cannot_leave_live_for_any_other_state", test_live_cannot_leave_live_for_any_other_state},
            {"from_failed_allowed_and_refused_transitions", test_from_failed_allowed_and_refused_transitions},
            {"unknown_moves_only_by_read_back_escalation_or_person",
             test_unknown_moves_only_by_read_back_escalation_or_person},
            {"from_waits_person_is_person_only", test_from_waits_person_is_person_only},
            {"worker_can_never_cause_due_or_waits_person", test_worker_can_never_cause_due_or_waits_person},
            {"apply_checks_unknown_lock_and_channel_mismatch", test_apply_checks_unknown_lock_and_channel_mismatch},
            {"apply_failed_retryable_rule_and_live_guard", test_apply_failed_retryable_rule_and_live_guard},
            {"apply_live_and_failed_enforce_tail_bounds_and_overflow",
             test_apply_live_and_failed_enforce_tail_bounds_and_overflow},
            {"apply_rejects_null_and_bad_actor", test_apply_rejects_null_and_bad_actor})
