#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

static void test_selector_by_post_lists_channels_sorted_with_live_addresses(ctest_t *test) {
    static const char address[] = "https://events.example/chan-4";
    editorial_pub_due chan_four = bench_make_due(42, 1, 4, EDITORIAL_MODE_API);
    editorial_pub_due chan_one = bench_make_due(42, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_due other_post = bench_make_due(99, 1, 2, EDITORIAL_MODE_API);
    editorial_pub_live live = {.live_utc = 500, .url_bytes = sizeof address - 1u, .channel = 4,
                               .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    publications_channel_view rows[4];
    uint8_t post_id[16];
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&chan_four, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(live.pub_id, chan_four.pub_id, 16u);
    CHECK(test, bench_fold_live(&live, NULL, address));
    CHECK(test, bench_fold_due(&chan_one));
    CHECK(test, bench_fold_due(&other_post));
    bench_post_id(post_id, 42);
    CHECK_EQ_U64(test, publications_by_post(publications_bench_book(), post_id, rows, 4), 2u);
    CHECK_EQ_U64(test, rows[0].channel, 1u);
    CHECK_EQ_U64(test, rows[0].state, EDITORIAL_PUB_DUE_STATE);
    CHECK_EQ_U64(test, rows[1].channel, 4u);
    CHECK_EQ_U64(test, rows[1].state, EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, core_str_eq(rows[1].url, core_str_from_cstr(address)));
}

static void test_selector_by_post_keeps_lowest_when_capped(ctest_t *test) {
    editorial_pub_due chan_five = bench_make_due(50, 1, 5, EDITORIAL_MODE_API);
    editorial_pub_due chan_two = bench_make_due(50, 1, 2, EDITORIAL_MODE_API);
    editorial_pub_due chan_one = bench_make_due(50, 1, 1, EDITORIAL_MODE_API);
    publications_channel_view row;
    uint8_t post_id[16];
    CHECK(test, publications_bench_open());
    CHECK(test, bench_fold_due(&chan_five));
    CHECK(test, bench_fold_due(&chan_two));
    CHECK(test, bench_fold_due(&chan_one));
    bench_post_id(post_id, 50);
    CHECK_EQ_U64(test, publications_by_post(publications_bench_book(), post_id, &row, 1), 3u);
    CHECK_EQ_U64(test, row.channel, 1u);
}

static bool seed_revisions(uint32_t count) {
    for (uint32_t revision = count; revision >= 1u; revision--) {
        editorial_pub_due due = bench_make_due(51, revision, 1u + revision % 2u, EDITORIAL_MODE_API);
        if (!bench_fold_due(&due)) return false;
    }
    return true;
}

static void test_selector_next_view_walks_every_publication_in_the_same_order(ctest_t *test) {
    static publications_channel_view rows[40];
    publications_channel_view item = {.channel = 0};
    editorial_pub_due other = bench_make_due(52, 1, 1, EDITORIAL_MODE_API);
    uint8_t post_id[16];
    CHECK(test, publications_bench_open());
    CHECK(test, bench_fold_due(&other));
    CHECK(test, seed_revisions(40));
    bench_post_id(post_id, 51);
    CHECK_EQ_U64(test, publications_by_post(publications_bench_book(), post_id, rows, 40), 40u);
    for (uint32_t row = 0; row < 40u; row++) {
        CHECK(test, publications_next_view(publications_bench_book(), post_id, &item));
        CHECK_EQ_MEM(test, item.pub_id, 16u, rows[row].pub_id, 16u);
    }
    CHECK(test, !publications_next_view(publications_bench_book(), post_id, &item));
    CHECK_EQ_MEM(test, item.pub_id, 16u, rows[39].pub_id, 16u);
}

static void test_selector_latest_by_post_keeps_the_end_of_the_same_order(ctest_t *test) {
    static publications_channel_view rows[40];
    static publications_channel_view latest[40];
    uint8_t post_id[16];
    CHECK(test, publications_bench_open());
    CHECK(test, seed_revisions(40));
    bench_post_id(post_id, 51);
    CHECK_EQ_U64(test, publications_by_post(publications_bench_book(), post_id, rows, 40), 40u);
    for (size_t room = 1; room <= 40u; room++) {
        CHECK_EQ_U64(test, publications_latest_by_post(publications_bench_book(), post_id, latest, room), 40u);
        for (size_t row = 0; row < room; row++) {
            CHECK_EQ_MEM(test, latest[row].pub_id, 16u, rows[40u - room + row].pub_id, 16u);
        }
    }
    CHECK_EQ_U64(test, publications_latest_by_post(publications_bench_book(), post_id, NULL, 1), 0u);
}

static void test_selector_waiting_person_lists_only_waiting_records(ctest_t *test) {
    editorial_pub_due waiting = bench_make_due(60, 1, 2, EDITORIAL_MODE_MANUAL);
    editorial_pub_due live = bench_make_due(61, 1, 3, EDITORIAL_MODE_API);
    const publications_record *rows[4];
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&waiting, EDITORIAL_PUB_WAITS_PERSON_STATE, 0));
    CHECK(test, bench_seed_to_state(&live, EDITORIAL_PUB_LIVE_STATE, 0));
    CHECK_EQ_U64(test, publications_waiting_person(publications_bench_book(), rows, 4), 1u);
    CHECK_EQ_MEM(test, rows[0]->pub_id, 16u, waiting.pub_id, 16u);
    CHECK_EQ_U64(test, publications_waiting_person(NULL, rows, 4), 0u);
}

static void test_selector_unknown_lists_earliest_next_check_first(ctest_t *test) {
    editorial_pub_due later_due = bench_make_due(70, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_due earlier_due = bench_make_due(71, 1, 2, EDITORIAL_MODE_API);
    editorial_pub_unknown later = {.call_seq = 1, .next_check_utc = 9000, .channel = 1,
                                   .reason = EDITORIAL_UNKNOWN_TIMEOUT, .checks_done = 2};
    editorial_pub_unknown earlier = {.call_seq = 2, .next_check_utc = 3000, .channel = 2,
                                     .reason = EDITORIAL_UNKNOWN_LOST, .checks_done = 1};
    publications_unknown_view rows[4];
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&later_due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    CHECK(test, bench_seed_to_state(&earlier_due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(later.pub_id, later_due.pub_id, 16u);
    memcpy(earlier.pub_id, earlier_due.pub_id, 16u);
    CHECK(test, bench_fold_unknown(&later));
    CHECK(test, bench_fold_unknown(&earlier));
    CHECK_EQ_U64(test, publications_unknown_list(publications_bench_book(), rows, 4), 2u);
    CHECK_EQ_I64(test, rows[0].next_check_utc, 3000);
    CHECK_EQ_U64(test, rows[0].channel, 2u);
    CHECK_EQ_U64(test, rows[0].checks_done, 1u);
    CHECK_EQ_I64(test, rows[1].next_check_utc, 9000);
    CHECK_EQ_U64(test, rows[1].channel, 1u);
}

static void test_selectors_handle_null_and_missing(ctest_t *test) {
    uint8_t zero[16] = {0};
    CHECK(test, publications_bench_open());
    CHECK_EQ_U64(test, publications_count(NULL), 0u);
    CHECK_EQ_U64(test, publications_free(NULL), 4096u);
    CHECK(test, publications_by_id(NULL, zero) == NULL);
    CHECK(test, publications_by_id(publications_bench_book(), zero) == NULL);
    CHECK(test, publications_channel_of(publications_bench_book(), 0) == NULL);
    CHECK(test, publications_channel_of(publications_bench_book(), 17) == NULL);
    CHECK_EQ_U64(test, publications_outcome_class(publications_bench_book(), 1), PUBLICATIONS_NO_CLASS);
    CHECK_EQ_U64(test, publications_by_post(publications_bench_book(), zero, NULL, 0), 0u);
    CHECK_EQ_U64(test, publications_unknown_list(publications_bench_book(), NULL, 0), 0u);
    CHECK(test, !publications_next_view(NULL, zero, NULL));
    CHECK(test, !publications_next_view(publications_bench_book(), zero, NULL));
}

static void test_selector_unclear_is_a_lost_answer_only(ctest_t *test) {
    publications_record record = {.state = EDITORIAL_PUB_UNKNOWN_STATE};
    CHECK(test, publications_unclear(&record));
    for (uint8_t reason = 0; reason < 8u; reason++) {
        record.state = EDITORIAL_PUB_WAITS_PERSON_STATE;
        record.reason = reason;
        CHECK_EQ_U64(test, publications_unclear(&record), reason == EDITORIAL_WAIT_UNKNOWN);
        record.state = EDITORIAL_PUB_LIVE_STATE;
        CHECK(test, !publications_unclear(&record));
    }
}

CTEST_SUITE("publications_select",
            {"selector_unclear_is_a_lost_answer_only", test_selector_unclear_is_a_lost_answer_only},
            {"selector_by_post_lists_channels_sorted_with_live_addresses",
             test_selector_by_post_lists_channels_sorted_with_live_addresses},
            {"selector_by_post_keeps_lowest_when_capped", test_selector_by_post_keeps_lowest_when_capped},
            {"selector_next_view_walks_every_publication_in_the_same_order",
             test_selector_next_view_walks_every_publication_in_the_same_order},
            {"selector_latest_by_post_keeps_the_end_of_the_same_order",
             test_selector_latest_by_post_keeps_the_end_of_the_same_order},
            {"selector_waiting_person_lists_only_waiting_records",
             test_selector_waiting_person_lists_only_waiting_records},
            {"selector_unknown_lists_earliest_next_check_first",
             test_selector_unknown_lists_earliest_next_check_first},
            {"selectors_handle_null_and_missing", test_selectors_handle_null_and_missing})
