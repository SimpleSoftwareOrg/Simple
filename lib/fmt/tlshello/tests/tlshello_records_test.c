#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/tlshello/tests/tlshello_kit.h"
#include "lib/fmt/tlshello/tlshello.h"

static tlskit_buf g_rec_msg;
static tlskit_buf g_rec_wire;
static tlshello_facts g_rec_facts;

static void check_ready_name(ctest_t *test, tlshello_result res, const tlshello_facts *facts, const char *want) {
    size_t want_len = strlen(want);
    CHECK_EQ_I64(test, res, TLSHELLO_READY);
    CHECK_EQ_U64(test, facts->why, TLSHELLO_WHY_NONE);
    CHECK_EQ_U64(test, facts->name_len, want_len);
    CHECK_EQ_U64(test, facts->name[want_len], 0);
    CHECK_EQ_MEM(test, facts->name, facts->name_len, want, want_len);
}

static void check_refused_why(ctest_t *test, tlshello_result res, const tlshello_facts *facts, tlshello_why why) {
    CHECK_EQ_I64(test, res, TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, facts->why, why);
}

static void test_null_args(ctest_t *test) {
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 1u);
    CHECK_EQ_I64(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, NULL), TLSHELLO_REFUSED);
    CHECK_EQ_I64(test, tlshello_read(NULL, 0u, &g_rec_facts), TLSHELLO_REFUSED);
    CHECK_EQ_I64(test, tlshello_read(NULL, 10u, &g_rec_facts), TLSHELLO_REFUSED);
    CHECK(test, !tlshello_asks(NULL, core_str_from_cstr("shop.example")));
    memset(&g_rec_facts, 0, sizeof g_rec_facts);
    CHECK(test, !tlshello_asks(&g_rec_facts, core_str_from_cstr("shop.example")));
}

static void test_plain_greeting_byte_by_byte(ctest_t *test) {
    size_t idx;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 1u);
    for (idx = 0; idx < g_rec_wire.len; idx++) {
        tlshello_result res = tlshello_read(g_rec_wire.data, idx, &g_rec_facts);
        CHECK_EQ_I64(test, res, TLSHELLO_MORE);
    }
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, g_rec_wire.len);
    CHECK_EQ_U64(test, g_rec_facts.encrypted, 0u);
}

static void test_key_share_1900_byte_by_byte(ctest_t *test) {
    size_t idx;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    size_t base_wire = g_rec_msg.len + 5u;
    size_t key_len = 1900u - base_wire - 4u;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, key_len);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 3u);
    CHECK_EQ_U64(test, g_rec_wire.len, 1900u);
    for (idx = 1; idx < g_rec_wire.len; idx++) {
        CHECK_EQ_I64(test, tlshello_read(g_rec_wire.data, idx, &g_rec_facts), TLSHELLO_MORE);
    }
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, 1900u);
    CHECK_EQ_U64(test, g_rec_facts.encrypted, 0u);
}

static void test_split_two_and_five_records(ctest_t *test) {
    size_t cuts_two[1] = {20u};
    size_t cuts_five[4] = {2u, 15u, 55u, 57u};
    size_t idx;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    tlskit_wrap_split(&g_rec_wire, &g_rec_msg, cuts_two, 1u);
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, g_rec_wire.len);
    tlskit_wrap_split(&g_rec_wire, &g_rec_msg, cuts_five, 4u);
    for (idx = 0; idx < g_rec_wire.len; idx++) {
        CHECK_EQ_I64(test, tlshello_read(g_rec_wire.data, idx, &g_rec_facts), TLSHELLO_MORE);
    }
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, g_rec_wire.len);
}

static void test_split_head_namelen_and_name(ctest_t *test) {
    size_t cuts[3] = {3u, 55u, 64u};
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    tlskit_wrap_split(&g_rec_wire, &g_rec_msg, cuts, 3u);
    CHECK_EQ_I64(test, tlshello_read(g_rec_wire.data, g_rec_wire.len - 1u, &g_rec_facts), TLSHELLO_MORE);
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, g_rec_wire.len);
}

static void test_record_size_zero_refused(ctest_t *test) {
    static const unsigned char zero_rec[5] = {22u, 3u, 1u, 0u, 0u};
    check_refused_why(test, tlshello_read(zero_rec, sizeof zero_rec, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_BROKEN);
}

static void test_exact_limit_and_over_limit(ctest_t *test) {
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    size_t exact_key = TLSHELLO_RAW_MAX - (g_rec_msg.len + 5u) - 4u;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, exact_key);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 1u);
    CHECK_EQ_U64(test, g_rec_wire.len, TLSHELLO_RAW_MAX);
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, TLSHELLO_RAW_MAX);
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, exact_key + 1u);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 1u);
    CHECK_EQ_U64(test, g_rec_wire.len, TLSHELLO_RAW_MAX + 1u);
    check_refused_why(test, tlshello_read(g_rec_wire.data, 5u, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_LONG);
    check_refused_why(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_LONG);
}

static void test_sixteen_mib_handshake_length(ctest_t *test) {
    static const unsigned char huge_hs[9] = {22u, 3u, 1u, 0u, 100u, 1u, 0xFFu, 0xFFu, 0xFFu};
    check_refused_why(test, tlshello_read(huge_hs, sizeof huge_hs, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_LONG);
}

static void test_limit_reached_without_end(ctest_t *test) {
    size_t cuts_over[1] = {TLSHELLO_RAW_MAX - 10u};
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    size_t exact_key = TLSHELLO_RAW_MAX - (g_rec_msg.len + 10u) - 4u + 1u;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, exact_key);
    tlskit_wrap_split(&g_rec_wire, &g_rec_msg, cuts_over, 1u);
    check_refused_why(test, tlshello_read(g_rec_wire.data, TLSHELLO_RAW_MAX, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_LONG);
    check_refused_why(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_LONG);
}

static void test_wrong_record_and_plaintext(ctest_t *test) {
    static const unsigned char app_data[6] = {23u, 3u, 3u, 0u, 1u, 0u};
    static const unsigned char http_get[] = "GET / HTTP/1.1\r\nHost: shop.example\r\n\r\n";
    static const unsigned char bad_ver[5] = {22u, 2u, 0u, 0u, 10u};
    static const unsigned char server_hello[9] = {22u, 3u, 3u, 0u, 4u, 2u, 0u, 0u, 0u};
    check_refused_why(test, tlshello_read(app_data, 1u, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_NOT_TLS);
    check_refused_why(test, tlshello_read(app_data, sizeof app_data, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_NOT_TLS);
    check_refused_why(test, tlshello_read(http_get, 1u, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_NOT_TLS);
    check_refused_why(test, tlshello_read(http_get, sizeof http_get - 1u, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_NOT_TLS);
    check_refused_why(test, tlshello_read(bad_ver, 2u, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_NOT_TLS);
    check_refused_why(test, tlshello_read(server_hello, 6u, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_BROKEN);
}

static void test_trailing_bytes_after_record_ignored(ctest_t *test) {
    size_t hello_len;
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 1u);
    hello_len = g_rec_wire.len;
    tlskit_push_bytes(&g_rec_wire, "junk-after-hello", 16u);
    check_ready_name(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, "shop.example");
    CHECK_EQ_U64(test, g_rec_facts.used, hello_len);
}

static void test_second_handshake_in_same_record_refused(ctest_t *test) {
    tlskit_build_simple(&g_rec_msg, "shop.example", 12u, 0u);
    tlskit_push_hello_head(&g_rec_msg, 0u);
    tlskit_wrap_one(&g_rec_wire, &g_rec_msg, 1u);
    check_refused_why(test, tlshello_read(g_rec_wire.data, g_rec_wire.len, &g_rec_facts), &g_rec_facts, TLSHELLO_WHY_BROKEN);
}

static void test_stale_facts_zeroed_on_call(ctest_t *test) {
    static const unsigned char one_byte[1] = {22u};
    memset(&g_rec_facts, 0x5Au, sizeof g_rec_facts);
    CHECK_EQ_I64(test, tlshello_read(one_byte, 1u, &g_rec_facts), TLSHELLO_MORE);
    CHECK_EQ_U64(test, g_rec_facts.used, 0u);
    CHECK_EQ_U64(test, g_rec_facts.name_len, 0u);
    CHECK_EQ_U64(test, g_rec_facts.why, TLSHELLO_WHY_NONE);
    CHECK_EQ_U64(test, g_rec_facts.encrypted, 0u);
    CHECK_EQ_U64(test, g_rec_facts.name[0], 0u);
}

CTEST_SUITE("tlshello_records",
    {"null_args", test_null_args},
    {"plain_greeting_byte_by_byte", test_plain_greeting_byte_by_byte},
    {"key_share_1900_byte_by_byte", test_key_share_1900_byte_by_byte},
    {"split_two_and_five_records", test_split_two_and_five_records},
    {"split_head_namelen_and_name", test_split_head_namelen_and_name},
    {"record_size_zero_refused", test_record_size_zero_refused},
    {"exact_limit_and_over_limit", test_exact_limit_and_over_limit},
    {"sixteen_mib_handshake_length", test_sixteen_mib_handshake_length},
    {"limit_reached_without_end", test_limit_reached_without_end},
    {"wrong_record_and_plaintext", test_wrong_record_and_plaintext},
    {"trailing_bytes_after_record_ignored", test_trailing_bytes_after_record_ignored},
    {"second_handshake_in_same_record_refused", test_second_handshake_in_same_record_refused},
    {"stale_facts_zeroed_on_call", test_stale_facts_zeroed_on_call})
