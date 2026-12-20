#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

static char hooks_in_big_body[16384];

static bool hooks_in_build_many_dms(uint32_t count, uint32_t start_num) {
    core_buf_t buf;
    if (!core_buf_init(&buf, hooks_in_big_body, sizeof hooks_in_big_body)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(
                               "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1700000100,\"messaging\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&buf, ',');
        core_buf_put_str(&buf, core_str_from_cstr(
                                   "{\"sender\":{\"id\":\"g1\"},\"recipient\":{\"id\":\"p1\"},"
                                   "\"timestamp\":1700000100000,\"message\":{\"mid\":\"m"));
        core_buf_put_u64(&buf, (uint64_t)(start_num + index));
        core_buf_put_str(&buf, core_str_from_cstr("\",\"text\":\"ok\"}}"));
    }
    core_buf_put_str(&buf, core_str_from_cstr("]}]}"));
    if (core_buf_overflow(&buf)) return false;
    hooks_in_big_body[core_buf_len(&buf)] = '\0';
    return true;
}

static void t_limits_and_sizes_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, HOOKS_IN_ACCOUNTS_MAX, 8);
    CHECK_EQ_U64(test, HOOKS_IN_DEDUP_CAP, 256);
    CHECK_EQ_U64(test, HOOKS_IN_ITEMS_MAX, 32);
    CHECK_EQ_U64(test, HOOKS_IN_DM_WINDOW_DEFAULT_S, 86400);
    CHECK_EQ_U64(test, HOOKS_IN_COMMENT_WINDOW_DEFAULT_S, 604800);
    CHECK_EQ_U64(test, HOOKS_IN_JSON_DEPTH, 16);
    CHECK_EQ_U64(test, HOOKS_IN_JSON_TOKENS_MAX, 8192);
    CHECK_EQ_U64(test, HOOKS_IN_ID_MAX_BYTES, 128);
    CHECK_EQ_U64(test, sizeof(hooks_in_account_slot), 40);
    CHECK_EQ_U64(test, sizeof(hooks_in_counters), 40);
    CHECK_EQ_U64(test, sizeof(hooks_in_book), 8576);
    CHECK_EQ_U64(test, sizeof(hooks_in_state), 8576);
}

static void t_thirty_three_items_keeps_thirty_two_and_cuts_one(ctest_t *test) {
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "p1"));
    CHECK(test, hooks_in_build_many_dms(33, 1));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, hooks_in_big_body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 32);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.accepted, 32);
    CHECK_EQ_U64(test, ended.cut, 1);
}

static void hooks_in_check_single_dm(ctest_t *test, uint32_t msg_num, uint16_t want_dup, uint16_t want_acc) {
    sources_hook_ended ended;
    CHECK(test, hooks_in_build_many_dms(1, msg_num));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000300, hooks_in_big_body, NULL));
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.duplicate, want_dup);
    CHECK_EQ_U64(test, ended.accepted, want_acc);
}

static void t_dedup_ring_evicts_oldest_after_256(ctest_t *test) {
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "p1"));
    for (uint32_t batch = 0; batch < 8; batch++) {
        CHECK(test, hooks_in_build_many_dms(32, 1 + batch * 32));
        CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, hooks_in_big_body, NULL));
    }
    CHECK_EQ_U64(test, hooks_in_dedup_count(hooks_in_bench_book()), 256);
    hooks_in_check_single_dm(test, 1, 1, 0);
    hooks_in_check_single_dm(test, 257, 0, 1);
    hooks_in_check_single_dm(test, 1, 0, 1);
}

static void hooks_in_check_malformed(ctest_t *test, uint8_t product, const char *body) {
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(product, "p1"));
    CHECK(test, hooks_in_bench_deliver_json(product, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.malformed, 1);
}

static void t_malformed_shapes_drop_whole_body(ctest_t *test) {
    static const char *const bad_page[] = {
        "{",
        "[]",
        "{\"object\":\"instagram\",\"entry\":[]}",
        "{\"object\":\"page\"}",
        "{\"entry\":[]}",
        "{\"object\":\"page\",\"entry\":{}}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1}]}",
        "{\"object\":\"page\",\"entry\":[{\"time\":1,\"messaging\":[]}]}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"messaging\":[]}]}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1,\"messaging\":[{\"sender\":{\"id\":\"g\"}}]}]}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1,\"messaging\":[{\"sender\":{\"id\":\"g\"},"
        "\"recipient\":{\"id\":\"p1\"},\"timestamp\":1,\"message\":{\"mid\":\"m\",\"is_echo\":1}}]}]}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1,\"changes\":[{\"field\":\"likes\","
        "\"value\":{\"id\":\"c\",\"from\":{\"id\":\"g\"}}}]}]}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1,\"changes\":[{\"field\":\"feed\","
        "\"value\":{\"id\":\"c\",\"from\":{\"id\":\"g\"},\"verb\":\"bad\"}}]}]}",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1,\"messaging\":[]}]} trailing",
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p1\",\"time\":1,\"messaging\":[{\"sender\":{\"id\":\"g\"},"
        "\"recipient\":{\"id\":\"p1\"},\"timestamp\":1,\"message\":{\"mid\":\"m\",\"text\":\"a\x01b\"}}]}]}",
    };
    for (size_t index = 0; index < sizeof bad_page / sizeof bad_page[0]; index++) {
        hooks_in_check_malformed(test, 1, bad_page[index]);
    }
}

static void hooks_in_check_bad_blob(ctest_t *test, const hooks_in_bench_delivery *spec) {
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_deliver(spec, NULL));
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.malformed, 1);
}

static void t_missing_empty_mismatch_blob_and_deep_json_malformed(ctest_t *test) {
    hooks_in_bench_delivery missing = {.bytes = (const unsigned char *)"{}", .arrived_utc = 1700000200,
                                       .length = 2, .claimed_bytes = 2, .product = 1, .store_blob = 0};
    hooks_in_bench_delivery empty = {.bytes = (const unsigned char *)"", .arrived_utc = 1700000200,
                                     .length = 0, .claimed_bytes = 0, .product = 1, .store_blob = 1};
    hooks_in_bench_delivery mismatch = {.bytes = (const unsigned char *)"{}", .arrived_utc = 1700000200,
                                        .length = 2, .claimed_bytes = 3, .product = 1, .store_blob = 1};
    CHECK(test, hooks_in_bench_open());
    hooks_in_check_bad_blob(test, &missing);
    hooks_in_check_bad_blob(test, &empty);
    hooks_in_check_bad_blob(test, &mismatch);
    hooks_in_check_malformed(test, 1,
                             "{\"object\":\"page\",\"x\":[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]],\"entry\":[]}");
}

CTEST_SUITE("hooks_in_limits",
            {"limits_and_sizes_pinned_by_literal", t_limits_and_sizes_pinned_by_literal},
            {"thirty_three_items_keeps_thirty_two_and_cuts_one",
             t_thirty_three_items_keeps_thirty_two_and_cuts_one},
            {"dedup_ring_evicts_oldest_after_256", t_dedup_ring_evicts_oldest_after_256},
            {"malformed_shapes_drop_whole_body", t_malformed_shapes_drop_whole_body},
            {"missing_empty_mismatch_blob_and_deep_json_malformed",
             t_missing_empty_mismatch_blob_and_deep_json_malformed})
