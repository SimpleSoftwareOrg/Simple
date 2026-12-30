#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static const unsigned char pub_derive_test_tail_abc[3] = {'a', 'b', 'c'};
static const unsigned char pub_derive_test_tail_ab[2] = {'a', 'b'};
static const unsigned char pub_derive_test_url_de[2] = {'d', 'e'};
static const unsigned char pub_derive_test_url_xy[2] = {'x', 'y'};
static unsigned char pub_derive_test_full_tail[128];
static unsigned char pub_derive_test_full_url[512];
static unsigned char pub_derive_test_event[681];
static publications_pending pub_derive_test_pending;
static char pub_derive_test_room[POSTING_PUB_DERIVE_LIVE_TAIL_MAX];
static publications_emitted pub_derive_test_emitted;

struct pub_derive_test_move_case {
    uint8_t state;
    uint8_t mode;
    uint8_t retryable;
    uint8_t to_state;
    uint8_t actor;
    uint8_t confirmed;
    uint8_t expected;
};

static const struct pub_derive_test_move_case pub_derive_test_move_cases[] = {
    {0u, 1u, 0u, 1u, 1u, 0u, 0u},
    {0u, 1u, 0u, 1u, 2u, 0u, 2u},
    {0u, 1u, 0u, 1u, 3u, 0u, 3u},
    {0u, 1u, 0u, 2u, 1u, 0u, 4u},
    {1u, 1u, 0u, 2u, 1u, 0u, 0u},
    {1u, 1u, 0u, 2u, 2u, 0u, 2u},
    {1u, 1u, 0u, 2u, 3u, 0u, 0u},
    {1u, 2u, 0u, 2u, 1u, 0u, 9u},
    {1u, 2u, 0u, 6u, 1u, 0u, 0u},
    {1u, 3u, 0u, 6u, 1u, 0u, 10u},
    {1u, 2u, 0u, 6u, 2u, 0u, 2u},
    {1u, 2u, 0u, 6u, 3u, 0u, 3u},
    {1u, 1u, 0u, 4u, 1u, 0u, 0u},
    {1u, 1u, 0u, 4u, 2u, 0u, 0u},
    {1u, 1u, 0u, 4u, 3u, 0u, 2u},
    {1u, 1u, 0u, 1u, 1u, 0u, 4u},
    {2u, 1u, 0u, 3u, 1u, 0u, 0u},
    {2u, 1u, 0u, 3u, 3u, 0u, 0u},
    {2u, 1u, 0u, 3u, 2u, 0u, 2u},
    {2u, 3u, 0u, 6u, 1u, 0u, 0u},
    {2u, 1u, 0u, 6u, 1u, 0u, 4u},
    {2u, 3u, 0u, 6u, 3u, 0u, 3u},
    {2u, 1u, 0u, 1u, 1u, 0u, 4u},
    {3u, 1u, 0u, 3u, 1u, 1u, 0u},
    {3u, 1u, 0u, 3u, 1u, 0u, 8u},
    {3u, 1u, 0u, 3u, 1u, 2u, 8u},
    {3u, 1u, 0u, 3u, 2u, 0u, 0u},
    {3u, 1u, 0u, 3u, 3u, 1u, 2u},
    {3u, 1u, 0u, 1u, 1u, 0u, 6u},
    {3u, 1u, 0u, 1u, 3u, 0u, 3u},
    {4u, 1u, 1u, 1u, 1u, 0u, 0u},
    {4u, 1u, 0u, 1u, 1u, 0u, 7u},
    {4u, 1u, 0u, 1u, 2u, 0u, 0u},
    {4u, 1u, 1u, 1u, 3u, 0u, 3u},
    {4u, 1u, 0u, 6u, 2u, 0u, 0u},
    {4u, 1u, 0u, 6u, 1u, 0u, 2u},
    {4u, 1u, 0u, 6u, 3u, 0u, 3u},
    {4u, 1u, 0u, 2u, 1u, 0u, 4u},
    {4u, 1u, 0u, 3u, 2u, 0u, 0u},
    {4u, 1u, 0u, 3u, 1u, 1u, 4u},
    {4u, 2u, 0u, 3u, 2u, 0u, 4u},
    {5u, 1u, 0u, 3u, 1u, 0u, 0u},
    {5u, 1u, 0u, 3u, 2u, 0u, 0u},
    {5u, 1u, 0u, 3u, 3u, 0u, 2u},
    {5u, 1u, 0u, 4u, 1u, 0u, 0u},
    {5u, 1u, 0u, 6u, 1u, 0u, 0u},
    {5u, 1u, 0u, 6u, 2u, 0u, 2u},
    {5u, 1u, 0u, 1u, 1u, 0u, 5u},
    {5u, 1u, 0u, 1u, 3u, 0u, 3u},
    {5u, 1u, 0u, 2u, 1u, 0u, 5u},
    {6u, 1u, 0u, 3u, 2u, 0u, 0u},
    {6u, 1u, 0u, 3u, 1u, 0u, 2u},
    {6u, 1u, 0u, 3u, 3u, 0u, 2u},
    {6u, 1u, 0u, 4u, 2u, 0u, 0u},
    {6u, 1u, 0u, 1u, 2u, 0u, 0u},
    {6u, 1u, 0u, 1u, 1u, 0u, 2u},
    {6u, 1u, 0u, 1u, 3u, 0u, 3u},
    {6u, 1u, 0u, 2u, 2u, 0u, 4u},
    {7u, 1u, 0u, 1u, 1u, 0u, 4u},
    {7u, 1u, 0u, 1u, 3u, 0u, 3u},
    {7u, 1u, 0u, 3u, 2u, 0u, 4u}
};

static bool pub_derive_test_wait_case(uint8_t state, uint8_t mode, uint8_t reason) {
    publications_record record = {0};
    record.state = state;
    record.mode = mode;
    return posting_pub_wait_allowed_in_fold(&record, reason);
}

static void t_pub_derive_posting_pub_pending_remote_len_edges(ctest_t *test) {
    memset(&pub_derive_test_pending, 0, sizeof pub_derive_test_pending);
    pub_derive_test_pending.tail_len = 640u;
    CHECK_EQ_U64(test, posting_pub_pending_remote_len(&pub_derive_test_pending, 512u), 128);
    CHECK_EQ_U64(test, posting_pub_pending_remote_len(&pub_derive_test_pending, 640u), 0);
    pub_derive_test_pending.tail_len = 100u;
    CHECK_EQ_U64(test, posting_pub_pending_remote_len(&pub_derive_test_pending, 0u), 100);
    CHECK_EQ_U64(test, posting_pub_pending_remote_len(&pub_derive_test_pending, 101u), 65535);
    pub_derive_test_pending.tail_len = 0u;
    CHECK_EQ_U64(test, posting_pub_pending_remote_len(&pub_derive_test_pending, 1u), 65535);
    pub_derive_test_pending.tail_len = 65535u;
    CHECK_EQ_U64(test, posting_pub_pending_remote_len(&pub_derive_test_pending, 512u), 65023);
}

static void t_pub_derive_posting_pub_fill_chan_live_copies_tail_and_url(ctest_t *test) {
    posting_pub_slice tail = {pub_derive_test_tail_abc, 3u};
    posting_pub_slice url = {pub_derive_test_url_de, 2u};
    memset(&pub_derive_test_pending, 0, sizeof pub_derive_test_pending);
    posting_pub_fill_chan_live(&pub_derive_test_pending, pub_derive_test_room, tail, url);
    CHECK_EQ_U64(test, pub_derive_test_pending.tail_len, 5);
    CHECK_EQ_U64(test, pub_derive_test_pending.url_bytes, 2);
    CHECK_EQ_U64(test, pub_derive_test_pending.confirmed, 0);
    CHECK_EQ_MEM(test, pub_derive_test_room, 5u, "abcde", 5u);
}

static void t_pub_derive_posting_pub_fill_chan_live_empty_parts(ctest_t *test) {
    posting_pub_slice tail = {NULL, 0u};
    posting_pub_slice url = {pub_derive_test_url_xy, 2u};
    memset(&pub_derive_test_pending, 0, sizeof pub_derive_test_pending);
    posting_pub_fill_chan_live(&pub_derive_test_pending, pub_derive_test_room, tail, url);
    CHECK_EQ_U64(test, pub_derive_test_pending.tail_len, 2);
    CHECK_EQ_U64(test, pub_derive_test_pending.url_bytes, 2);
    CHECK_EQ_U64(test, pub_derive_test_pending.confirmed, 0);
    CHECK_EQ_MEM(test, pub_derive_test_room, 2u, "xy", 2u);
    tail = (posting_pub_slice){pub_derive_test_tail_ab, 2u};
    url = (posting_pub_slice){NULL, 0u};
    memset(&pub_derive_test_pending, 0, sizeof pub_derive_test_pending);
    posting_pub_fill_chan_live(&pub_derive_test_pending, pub_derive_test_room, tail, url);
    CHECK_EQ_U64(test, pub_derive_test_pending.tail_len, 2);
    CHECK_EQ_U64(test, pub_derive_test_pending.url_bytes, 0);
    CHECK_EQ_U64(test, pub_derive_test_pending.confirmed, 0);
    CHECK_EQ_MEM(test, pub_derive_test_room, 2u, "ab", 2u);
}

static void t_pub_derive_posting_pub_fill_chan_live_full_capacity(ctest_t *test) {
    posting_pub_slice tail = {pub_derive_test_full_tail, 128u};
    posting_pub_slice url = {pub_derive_test_full_url, 512u};
    memset(pub_derive_test_full_tail, 't', sizeof pub_derive_test_full_tail);
    memset(pub_derive_test_full_url, 'u', sizeof pub_derive_test_full_url);
    memset(&pub_derive_test_pending, 0, sizeof pub_derive_test_pending);
    posting_pub_fill_chan_live(&pub_derive_test_pending, pub_derive_test_room, tail, url);
    CHECK_EQ_U64(test, pub_derive_test_pending.tail_len, 640);
    CHECK_EQ_U64(test, pub_derive_test_pending.url_bytes, 512);
    CHECK_EQ_U64(test, pub_derive_test_pending.confirmed, 0);
    CHECK_EQ_MEM(test, pub_derive_test_room, 128u, pub_derive_test_full_tail, 128u);
    CHECK_EQ_MEM(test, pub_derive_test_room + 128u, 512u, pub_derive_test_full_url, 512u);
}

static void t_pub_derive_posting_pub_write_fixed_full_and_empty(ctest_t *test) {
    memset(pub_derive_test_event, 0x5A, sizeof pub_derive_test_event);
    memset(&pub_derive_test_emitted, 0xAA, sizeof pub_derive_test_emitted);
    posting_pub_write_fixed(&pub_derive_test_emitted, 0x1234u, pub_derive_test_event, 680u);
    CHECK_EQ_U64(test, pub_derive_test_emitted.kind, 0x1234u);
    CHECK_EQ_U64(test, pub_derive_test_emitted.len, 680);
    CHECK_EQ_MEM(test, pub_derive_test_emitted.payload, 680u, pub_derive_test_event, 680u);
    memset(&pub_derive_test_emitted, 0xAA, sizeof pub_derive_test_emitted);
    posting_pub_write_fixed(&pub_derive_test_emitted, 7u, pub_derive_test_event, 0u);
    CHECK_EQ_U64(test, pub_derive_test_emitted.kind, 7);
    CHECK_EQ_U64(test, pub_derive_test_emitted.len, 0);
    CHECK_EQ_U64(test, pub_derive_test_emitted.payload[0], 0);
    CHECK_EQ_U64(test, pub_derive_test_emitted.payload[679], 0);
}

static void t_pub_derive_posting_pub_write_fixed_over_capacity_and_null(ctest_t *test) {
    memset(pub_derive_test_event, 0x5A, sizeof pub_derive_test_event);
    memset(&pub_derive_test_emitted, 0xAA, sizeof pub_derive_test_emitted);
    posting_pub_write_fixed(&pub_derive_test_emitted, 9u, pub_derive_test_event, 681u);
    CHECK_EQ_U64(test, pub_derive_test_emitted.kind, 0);
    CHECK_EQ_U64(test, pub_derive_test_emitted.len, 0);
    CHECK_EQ_U64(test, pub_derive_test_emitted.payload[0], 0);
    CHECK_EQ_U64(test, pub_derive_test_emitted.payload[679], 0);
    posting_pub_write_fixed(NULL, 9u, pub_derive_test_event, 10u);
    CHECK_EQ_U64(test, pub_derive_test_event[0], 0x5A);
}

static void t_pub_derive_posting_pub_bump_counter_edges(ctest_t *test) {
    uint32_t counter = 0u;
    posting_pub_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 1);
    counter = 4294967294u;
    posting_pub_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 4294967295u);
    posting_pub_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 4294967295u);
    counter = 123u;
    posting_pub_bump_counter(&counter);
    CHECK_EQ_U64(test, counter, 124);
}

static void t_pub_derive_posting_pub_flight_actor_map_edges(ctest_t *test) {
    CHECK_EQ_U64(test, posting_pub_flight_actor_map(1u), 1);
    CHECK_EQ_U64(test, posting_pub_flight_actor_map(2u), 3);
    CHECK_EQ_U64(test, posting_pub_flight_actor_map(0u), 0);
    CHECK_EQ_U64(test, posting_pub_flight_actor_map(3u), 0);
    CHECK_EQ_U64(test, posting_pub_flight_actor_map(255u), 0);
}

static void t_pub_derive_posting_pub_wait_allowed_in_fold_due_and_flight(ctest_t *test) {
    CHECK_EQ_U64(test, pub_derive_test_wait_case(1u, 2u, 0u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(1u, 2u, 5u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(1u, 3u, 5u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(1u, 3u, 4u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(1u, 1u, 5u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(1u, 0u, 0u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(2u, 3u, 0u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(2u, 3u, 5u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(2u, 2u, 0u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(2u, 1u, 5u), 0);
}

static void t_pub_derive_posting_pub_wait_allowed_in_fold_other_states(ctest_t *test) {
    CHECK_EQ_U64(test, pub_derive_test_wait_case(4u, 1u, 0u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(4u, 2u, 1u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(5u, 1u, 1u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(5u, 3u, 5u), 1);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(3u, 3u, 5u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(6u, 2u, 5u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(0u, 3u, 5u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(7u, 2u, 0u), 0);
    CHECK_EQ_U64(test, pub_derive_test_wait_case(255u, 3u, 5u), 0);
}

static void pub_derive_test_run_moves(ctest_t *test, const struct pub_derive_test_move_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        publications_record record = {0};
        record.state = cases[index].state;
        record.mode = cases[index].mode;
        record.retryable = cases[index].retryable;
        CHECK_EQ_U64(test, posting_pub_check_move_step(&record, cases[index].to_state, cases[index].actor,
                                                       cases[index].confirmed), cases[index].expected);
    }
}

static void t_pub_derive_posting_pub_check_move_step_maps_record(ctest_t *test) {
    pub_derive_test_run_moves(test, pub_derive_test_move_cases,
                              sizeof pub_derive_test_move_cases / sizeof pub_derive_test_move_cases[0]);
}

static void t_pub_derive_a_failed_first_post_is_no_change(ctest_t *test) {
    publications_record record = {.state = 4u, .mode = 1u};
    CHECK_EQ_U64(test, posting_pub_check_move_step(&record, 3u, 2u, 0u), 0);
    record.due_utc = 1800000000;
    CHECK_EQ_U64(test, posting_pub_check_move_step(&record, 3u, 2u, 0u), 4);
}

static void t_pub_derive_a_lost_answer_stays_unclear_while_a_person_is_asked(ctest_t *test) {
    publications_record record = {.state = POSTING_PUB_DERIVE_UNKNOWN_STATE};
    CHECK(test, publications_unclear(&record));
    record = (publications_record){.state = POSTING_PUB_DERIVE_WAITS_PERSON_STATE, .reason = POSTING_PUB_DERIVE_WAIT_UNKNOWN};
    CHECK(test, publications_unclear(&record));
    record.reason = POSTING_PUB_DERIVE_WAIT_DESK_CONTENT;
    CHECK(test, !publications_unclear(&record));
    record = (publications_record){.state = POSTING_PUB_DERIVE_LIVE_STATE, .reason = POSTING_PUB_DERIVE_WAIT_UNKNOWN};
    CHECK(test, !publications_unclear(&record));
}

static void t_pub_derive_only_a_post_nobody_called_for_is_unsent(ctest_t *test) {
    const publications_record unsent = {.state = 4u, .mode = 1u, .actor = 1u, .due_utc = 1800000000};
    publications_record record = unsent;
    CHECK(test, posting_pub_is_unsent(&record));
    CHECK_EQ_U64(test, posting_pub_check_move_step(&record, 3u, 2u, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_check_move_step(&record, 3u, 1u, 0u), 4);
    for (uint8_t outcome = 1u; outcome <= 10u; outcome++) {
        record.outcome = outcome;
        CHECK(test, !posting_pub_is_unsent(&record));
    }
    record = unsent;
    record.due_utc = 0;
    CHECK(test, !posting_pub_is_unsent(&record));
    record = unsent;
    record.mode = 2u;
    CHECK(test, !posting_pub_is_unsent(&record));
    record = unsent;
    record.actor = 3u;
    CHECK(test, !posting_pub_is_unsent(&record));
    record = unsent;
    record.state = 5u;
    CHECK(test, !posting_pub_is_unsent(&record));
}

CTEST_SUITE("posting_pub_derive_helpers",
            {"a_lost_answer_stays_unclear_while_a_person_is_asked", t_pub_derive_a_lost_answer_stays_unclear_while_a_person_is_asked},
            {"only_a_post_nobody_called_for_is_unsent", t_pub_derive_only_a_post_nobody_called_for_is_unsent},
            {"a_failed_first_post_is_no_change", t_pub_derive_a_failed_first_post_is_no_change},
            {"posting_pub_pending_remote_len_edges", t_pub_derive_posting_pub_pending_remote_len_edges},
            {"posting_pub_fill_chan_live_copies_tail_and_url",
             t_pub_derive_posting_pub_fill_chan_live_copies_tail_and_url},
            {"posting_pub_fill_chan_live_empty_parts", t_pub_derive_posting_pub_fill_chan_live_empty_parts},
            {"posting_pub_fill_chan_live_full_capacity", t_pub_derive_posting_pub_fill_chan_live_full_capacity},
            {"posting_pub_write_fixed_full_and_empty", t_pub_derive_posting_pub_write_fixed_full_and_empty},
            {"posting_pub_write_fixed_over_capacity_and_null",
             t_pub_derive_posting_pub_write_fixed_over_capacity_and_null},
            {"posting_pub_bump_counter_edges", t_pub_derive_posting_pub_bump_counter_edges},
            {"posting_pub_flight_actor_map_edges", t_pub_derive_posting_pub_flight_actor_map_edges},
            {"posting_pub_wait_allowed_in_fold_due_and_flight",
             t_pub_derive_posting_pub_wait_allowed_in_fold_due_and_flight},
            {"posting_pub_wait_allowed_in_fold_other_states",
             t_pub_derive_posting_pub_wait_allowed_in_fold_other_states},
            {"posting_pub_check_move_step_maps_record", t_pub_derive_posting_pub_check_move_step_maps_record})
