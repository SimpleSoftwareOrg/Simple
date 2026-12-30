#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

static publications_book full_book_copy;
static publications_emitted emitted_buf;

static void test_sizes_and_limits_are_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(publications_record), 128u);
    CHECK_EQ_U64(test, sizeof(publications_channel), 8u);
    CHECK_EQ_U64(test, sizeof(publications_book), 9213736u);
    CHECK_EQ_U64(test, sizeof(publications_address_slot), 536u);
    CHECK_EQ_U64(test, PUBLICATIONS_ADDRESS_CAP, 32u);
    CHECK_EQ_U64(test, PUBLICATIONS_CAP, 4096u);
    CHECK_EQ_U64(test, PUBLICATIONS_INDEX_SLOTS, 8192u);
    CHECK_EQ_U64(test, EDITORIAL_REMOTE_ID_MAX, 128u);
    CHECK_EQ_U64(test, EDITORIAL_URL_MAX, 512u);
    CHECK_EQ_U64(test, EDITORIAL_LIVE_TAIL_MAX, 640u);
    CHECK_EQ_U64(test, EDITORIAL_ERROR_MAX, 512u);
    CHECK_EQ_U64(test, EDITORIAL_NOTE_MAX, 512u);
    CHECK_EQ_U64(test, EDITORIAL_CHANNELS_MAX, 16u);
}

static void test_key_matches_sha256_prefix(ctest_t *test) {
    static const uint8_t expected[16] = {0x9a, 0x98, 0x06, 0x9a, 0xe5, 0xb7, 0xa9, 0x1f,
                                         0x3b, 0x20, 0x9f, 0xc6, 0xb0, 0xb4, 0xcc, 0x50};
    uint8_t post_id[16];
    uint8_t key[16];
    bench_post_id(post_id, 1);
    CHECK(test, publications_key(post_id, 2, 3, key));
    CHECK_EQ_MEM(test, key, 16u, expected, 16u);
}

static void test_key_rejects_bad_arguments(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t key[16];
    bench_post_id(post_id, 1);
    CHECK(test, !publications_key(NULL, 1, 1, key));
    CHECK(test, !publications_key(post_id, 1, 1, NULL));
    CHECK(test, !publications_key(post_id, 1, 0, key));
    CHECK(test, !publications_key(post_id, 1, 17, key));
}

static void test_key_differs_on_revision_and_channel(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t first[16];
    uint8_t second[16];
    uint8_t third[16];
    bench_post_id(post_id, 5);
    CHECK(test, publications_key(post_id, 1, 1, first));
    CHECK(test, publications_key(post_id, 2, 1, second));
    CHECK(test, publications_key(post_id, 1, 2, third));
    CHECK(test, memcmp(first, second, 16u) != 0);
    CHECK(test, memcmp(first, third, 16u) != 0);
}

static void test_first_due_computes_zero_key_and_emits(ctest_t *test) {
    editorial_pub_due request;
    editorial_pub_due emitted;
    publications_move move = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    uint8_t expected[16];
    CHECK(test, publications_bench_open());
    request = bench_make_due(7, 1, 2, EDITORIAL_MODE_API);
    memcpy(expected, request.pub_id, 16u);
    memset(request.pub_id, 0, 16u);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &request, &emitted_buf), PUB_REASON_OK);
    CHECK_EQ_U64(test, emitted_buf.kind, EDITORIAL_PUB_DUE);
    CHECK_EQ_U64(test, emitted_buf.len, sizeof emitted);
    memcpy(&emitted, emitted_buf.payload, sizeof emitted);
    CHECK_EQ_MEM(test, emitted.pub_id, 16u, expected, 16u);
}

static void test_mismatched_key_is_refused(ctest_t *test) {
    editorial_pub_due request;
    publications_move move = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    request = bench_make_due(7, 1, 2, EDITORIAL_MODE_API);
    request.pub_id[0] ^= 0xFFu;
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &request, &emitted_buf), PUB_REASON_BAD_KEY);
    CHECK_EQ_U64(test, emitted_buf.kind, EDITORIAL_REJECTED);
    CHECK_EQ_U64(test, publications_bench_book()->count, 0u);
}

static void test_second_due_with_same_key_returns_first_and_stores_nothing(ctest_t *test) {
    editorial_pub_due first;
    editorial_pub_due second;
    editorial_pub_due emitted;
    publications_move move = {.time_us = 2000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    first = bench_make_due(9, 3, 4, EDITORIAL_MODE_API);
    first.due_utc = 1111;
    CHECK(test, bench_fold_due(&first));
    second = bench_make_due(9, 3, 4, EDITORIAL_MODE_DESK);
    second.due_utc = 9999;
    second.attempt = 2;
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &second, &emitted_buf), PUB_REASON_DUPLICATE);
    CHECK_EQ_U64(test, emitted_buf.kind, EDITORIAL_PUB_DUE);
    memcpy(&emitted, emitted_buf.payload, sizeof emitted);
    CHECK_EQ_I64(test, emitted.due_utc, 1111);
    CHECK_EQ_U64(test, emitted.mode, EDITORIAL_MODE_API);
    CHECK(test, bench_fold_due(&emitted));
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 1u);
    CHECK_EQ_I64(test, publications_by_id(publications_bench_book(), first.pub_id)->due_utc, 1111);
}

static void test_capacity_4096_refuses_new_publication_with_full(ctest_t *test) {
    editorial_pub_due request;
    editorial_rejected rejected;
    publications_move move = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    memcpy(&full_book_copy, publications_bench_book(), sizeof full_book_copy);
    full_book_copy.count = 4096u;
    CHECK(test, publications_bench_preset(&full_book_copy));
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 4096u);
    CHECK_EQ_U64(test, publications_free(publications_bench_book()), 0u);
    request = bench_make_due(9999, 1, 1, EDITORIAL_MODE_API);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &request, &emitted_buf), PUB_REASON_FULL);
    CHECK_EQ_U64(test, emitted_buf.kind, EDITORIAL_REJECTED);
    memcpy(&rejected, emitted_buf.payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, EDITORIAL_REJECTED_FULL);
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 4096u);
}

static void test_invalid_due_fields_are_refused(ctest_t *test) {
    editorial_pub_due bad;
    publications_move move = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    bad = bench_make_due(1, 1, 1, EDITORIAL_MODE_API);
    memset(bad.post_id, 0, 16u);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &bad, &emitted_buf), PUB_REASON_BAD_POST);
    bad = bench_make_due(1, 0, 1, EDITORIAL_MODE_API);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &bad, &emitted_buf), PUB_REASON_BAD_REVISION);
    bad = bench_make_due(1, 1, 1, EDITORIAL_MODE_API);
    bad.channel = 17;
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &bad, &emitted_buf), PUB_REASON_BAD_CHANNEL);
    bad = bench_make_due(1, 1, 1, 4);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &bad, &emitted_buf), PUB_REASON_BAD_MODE);
    bad = bench_make_due(1, 1, 1, EDITORIAL_MODE_API);
    bad.attempt = 101;
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &move, &bad, &emitted_buf), PUB_REASON_BAD_ATTEMPT);
}

static void test_worker_and_person_cannot_create_new_due(ctest_t *test) {
    editorial_pub_due request;
    publications_move worker = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_WORKER};
    publications_move person = {.time_us = 1000, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    CHECK(test, publications_bench_open());
    request = bench_make_due(10, 1, 1, EDITORIAL_MODE_API);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &worker, &request, &emitted_buf),
                 PUB_REASON_WORKER_FORBIDDEN);
    CHECK_EQ_I64(test, publications_apply_due(publications_bench_book(), &person, &request, &emitted_buf), PUB_REASON_BAD_ACTOR);
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 0u);
}

static void test_fold_ignores_due_past_capacity_without_partial_state(ctest_t *test) {
    editorial_pub_due request;
    CHECK(test, publications_bench_open());
    memcpy(&full_book_copy, publications_bench_book(), sizeof full_book_copy);
    full_book_copy.count = 4096u;
    CHECK(test, publications_bench_preset(&full_book_copy));
    request = bench_make_due(555, 1, 1, EDITORIAL_MODE_API);
    CHECK(test, bench_fold_due(&request));
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 4096u);
    CHECK(test, publications_by_id(publications_bench_book(), request.pub_id) == NULL);
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, 1u);
}

CTEST_SUITE("publications_key",
            {"sizes_and_limits_are_pinned_by_value", test_sizes_and_limits_are_pinned_by_value},
            {"key_matches_sha256_prefix", test_key_matches_sha256_prefix},
            {"key_rejects_bad_arguments", test_key_rejects_bad_arguments},
            {"key_differs_on_revision_and_channel", test_key_differs_on_revision_and_channel},
            {"first_due_computes_zero_key_and_emits", test_first_due_computes_zero_key_and_emits},
            {"mismatched_key_is_refused", test_mismatched_key_is_refused},
            {"second_due_with_same_key_returns_first_and_stores_nothing",
             test_second_due_with_same_key_returns_first_and_stores_nothing},
            {"capacity_4096_refuses_new_publication_with_full", test_capacity_4096_refuses_new_publication_with_full},
            {"invalid_due_fields_are_refused", test_invalid_due_fields_are_refused},
            {"worker_and_person_cannot_create_new_due", test_worker_and_person_cannot_create_new_due},
            {"fold_ignores_due_past_capacity_without_partial_state",
             test_fold_ignores_due_past_capacity_without_partial_state})
