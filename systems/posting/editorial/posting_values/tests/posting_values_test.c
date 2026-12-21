#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static void posting_values_test_url(char *buf, size_t len) {
    memset(buf, 'a', len);
    memcpy(buf, "https://", 8u);
}

static void t_posting_values_all_zero_boundary(ctest_t *test) {
    const uint8_t zeros[4] = {0u, 0u, 0u, 0u};
    const uint8_t one[4] = {0u, 0u, 1u, 0u};
    CHECK(test, posting_values_all_zero(zeros, 0u));
    CHECK(test, posting_values_all_zero(zeros, 4u));
    CHECK(test, !posting_values_all_zero(one, 4u));
}

static void t_posting_values_narrow_u8_boundary(ctest_t *test) {
    uint8_t out = 0u;
    CHECK(test, posting_values_narrow_u8(255u, &out));
    CHECK_EQ_U64(test, out, 255u);
    out = 7u;
    CHECK(test, !posting_values_narrow_u8(256u, &out));
    CHECK_EQ_U64(test, out, 7u);
    CHECK(test, !posting_values_narrow_u8(0u, NULL));
}

static void t_posting_values_narrow_u16_boundary(ctest_t *test) {
    uint16_t out = 0u;
    CHECK(test, posting_values_narrow_u16(65535u, &out));
    CHECK_EQ_U64(test, out, 65535u);
    out = 9u;
    CHECK(test, !posting_values_narrow_u16(65536u, &out));
    CHECK_EQ_U64(test, out, 9u);
    CHECK(test, !posting_values_narrow_u16(0u, NULL));
}

static void t_posting_values_narrow_u32_boundary(ctest_t *test) {
    uint32_t out = 0u;
    CHECK(test, posting_values_narrow_u32(4294967295u, &out));
    CHECK_EQ_U64(test, out, 4294967295u);
    out = 11u;
    CHECK(test, !posting_values_narrow_u32(4294967296ULL, &out));
    CHECK_EQ_U64(test, out, 11u);
    CHECK(test, !posting_values_narrow_u32(0u, NULL));
}

static void t_posting_values_narrow_i32_boundary(ctest_t *test) {
    int32_t out = 0;
    CHECK(test, posting_values_narrow_i32(2147483647LL, &out));
    CHECK_EQ_I64(test, out, 2147483647);
    CHECK(test, posting_values_narrow_i32(-2147483648LL, &out));
    CHECK_EQ_I64(test, out, -2147483648);
    CHECK(test, posting_values_narrow_i32(-7LL, &out));
    CHECK_EQ_I64(test, out, -7);
    out = 13;
    CHECK(test, !posting_values_narrow_i32(2147483648LL, &out));
    CHECK(test, !posting_values_narrow_i32(-2147483649LL, &out));
    CHECK_EQ_I64(test, out, 13);
    CHECK(test, !posting_values_narrow_i32(0LL, NULL));
}

static void t_posting_values_valid_name_edges(ctest_t *test) {
    core_str_t longest = core_str_from_cstr("abcdefghijklmnopqrstuvwxyz012345");
    core_str_t longer = core_str_from_cstr("abcdefghijklmnopqrstuvwxyz0123456");
    CHECK(test, posting_values_valid_name(longest));
    CHECK(test, !posting_values_valid_name(longer));
    CHECK(test, posting_values_valid_name(core_str_from_cstr("a0_-")));
    CHECK(test, !posting_values_valid_name(core_str_from_cstr("")));
    CHECK(test, !posting_values_valid_name(core_str_from_cstr("Upper")));
    CHECK(test, !posting_values_valid_name(core_str_from_cstr("bad name")));
    CHECK(test, !posting_values_valid_name((core_str_t){.ptr = NULL, .len = 1u}));
}

static void t_posting_values_valid_lang_edges(ctest_t *test) {
    CHECK(test, posting_values_valid_lang(core_str_from_cstr("az")));
    CHECK(test, !posting_values_valid_lang(core_str_from_cstr("a")));
    CHECK(test, !posting_values_valid_lang(core_str_from_cstr("azz")));
    CHECK(test, !posting_values_valid_lang(core_str_from_cstr("AZ")));
    CHECK(test, !posting_values_valid_lang(core_str_from_cstr("a1")));
    CHECK(test, !posting_values_valid_lang((core_str_t){.ptr = NULL, .len = 2u}));
}

static void t_posting_values_valid_https_url_edges(ctest_t *test) {
    char url[258];
    posting_values_test_url(url, 256u);
    CHECK(test, posting_values_valid_https_url((core_str_t){.ptr = url, .len = 256u}));
    posting_values_test_url(url, 257u);
    CHECK(test, !posting_values_valid_https_url((core_str_t){.ptr = url, .len = 257u}));
    posting_values_test_url(url, 8u);
    CHECK(test, !posting_values_valid_https_url((core_str_t){.ptr = url, .len = 8u}));
    CHECK(test, posting_values_valid_https_url(core_str_from_cstr("https://a")));
}

static void t_posting_values_valid_https_url_refused(ctest_t *test) {
    CHECK(test, !posting_values_valid_https_url(core_str_from_cstr("http://a")));
    CHECK(test, !posting_values_valid_https_url(core_str_from_cstr("https:///a")));
    CHECK(test, !posting_values_valid_https_url(core_str_from_cstr("https://?a")));
    CHECK(test, !posting_values_valid_https_url(core_str_from_cstr("https://#a")));
    CHECK(test, !posting_values_valid_https_url(core_str_from_cstr("https://a b")));
    CHECK(test, !posting_values_valid_https_url(core_str_from_cstr("https://a\x7f")));
    CHECK(test, !posting_values_valid_https_url((core_str_t){.ptr = NULL, .len = 10u}));
}

static void t_posting_values_valid_route_val_edges(ctest_t *test) {
    char value[65];
    memset(value, '!', sizeof value);
    CHECK(test, posting_values_valid_route_val((core_str_t){.ptr = value, .len = 64u}));
    CHECK(test, !posting_values_valid_route_val((core_str_t){.ptr = value, .len = 65u}));
    CHECK(test, posting_values_valid_route_val(core_str_from_cstr("~")));
    CHECK(test, !posting_values_valid_route_val(core_str_from_cstr("")));
    CHECK(test, !posting_values_valid_route_val(core_str_from_cstr("bad value")));
    CHECK(test, !posting_values_valid_route_val(core_str_from_cstr("bad\x7fvalue")));
    CHECK(test, !posting_values_valid_route_val((core_str_t){.ptr = NULL, .len = 1u}));
}

static void t_posting_values_valid_term_text_edges(ctest_t *test) {
    char longest[65];
    memset(longest, 'a', sizeof longest);
    CHECK(test, posting_values_valid_term_text((core_str_t){.ptr = longest, .len = 64u}));
    CHECK(test, !posting_values_valid_term_text((core_str_t){.ptr = longest, .len = 65u}));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("")));
    CHECK(test, !posting_values_valid_term_text((core_str_t){.ptr = NULL, .len = 1u}));
    CHECK(test, posting_values_valid_term_text(core_str_from_cstr("caf\xC3\xA9")));
    CHECK(test, posting_values_valid_term_text(core_str_from_cstr("\xE2\x82\xAC")));
    CHECK(test, posting_values_valid_term_text(core_str_from_cstr("\xF0\x9F\x98\x80")));
}

static void t_posting_values_valid_term_text_refused(ctest_t *test) {
    CHECK(test, !posting_values_valid_term_text((core_str_t){.ptr = "a\0b", .len = 3u}));
    CHECK(test, !posting_values_valid_term_text((core_str_t){.ptr = "a\x1F", .len = 2u}));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("a\x7f")));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("\x80")));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("\xC0\xAF")));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("\xED\xA0\x80")));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("\xF4\x90\x80\x80")));
    CHECK(test, !posting_values_valid_term_text(core_str_from_cstr("\xC3")));
}

static void t_posting_values_parse_hex_id_edges(ctest_t *test) {
    uint8_t out[16] = {0};
    const uint8_t expect[16] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u};
    CHECK(test, posting_values_parse_hex_id(core_str_from_cstr("000102030405060708090a0b0c0d0e0f"), out));
    CHECK_EQ_MEM(test, out, 16, expect, 16);
    memset(out, 0, sizeof out);
    CHECK(test, !posting_values_parse_hex_id(core_str_from_cstr("000102030405060708090A0B0C0D0E0F"), out));
    CHECK(test, !posting_values_parse_hex_id(core_str_from_cstr("000102030405060708090a0b0c0d0e0"), out));
    CHECK(test, !posting_values_parse_hex_id(core_str_from_cstr("000102030405060708090a0b0c0d0e0f0"), out));
    CHECK(test, !posting_values_parse_hex_id(core_str_from_cstr("000102030405060708090a0b0c0d0e0g"), out));
    CHECK(test, !posting_values_parse_hex_id((core_str_t){.ptr = NULL, .len = 32u}, out));
    CHECK_EQ_U64(test, out[0], 0u);
}

static void t_posting_values_hash_bytes_digest(ctest_t *test) {
    const uint8_t expect[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    uint8_t digest[32] = {0};
    posting_values_hash_bytes("abc", 3u, digest);
    CHECK_EQ_MEM(test, digest, 32, expect, 32);
}

static void t_posting_values_zone_valid_edges(ctest_t *test) {
    editorial_rule_zone_set zone = {0};
    CHECK(test, posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.std_offset_s = 64800, .dst_offset_s = 64800};
    CHECK(test, posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.std_offset_s = 7200, .dst_offset_s = 10800,
        .dst_start_month = 3u, .dst_start_hour_utc = 1u, .dst_end_month = 10u, .dst_end_hour_utc = 23u};
    CHECK(test, posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.std_offset_s = 64801, .dst_offset_s = 64801};
    CHECK(test, !posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.std_offset_s = -64801, .dst_offset_s = -64801};
    CHECK(test, !posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.std_offset_s = 0, .dst_offset_s = 3600};
    CHECK(test, !posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.std_offset_s = 0, .dst_offset_s = 0, .dst_start_hour_utc = 1u};
    CHECK(test, !posting_values_zone_valid(&zone));
}

static void t_posting_values_zone_valid_refused(ctest_t *test) {
    editorial_rule_zone_set zone = {.dst_start_month = 0u, .dst_end_month = 1u};
    CHECK(test, !posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.dst_start_month = 3u, .dst_start_hour_utc = 24u, .dst_end_month = 10u};
    CHECK(test, !posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.dst_start_month = 3u, .dst_end_month = 3u};
    CHECK(test, !posting_values_zone_valid(&zone));
    zone = (editorial_rule_zone_set){.dst_start_month = 13u, .dst_end_month = 10u};
    CHECK(test, !posting_values_zone_valid(&zone));
}

static void t_posting_values_same_email_edges(ctest_t *test) {
    char left[65];
    char right[65];
    memset(left, 'a', sizeof left);
    memset(right, 'A', sizeof right);
    CHECK(test, posting_values_same_email("owner@example.test", 18u, "OWNER@EXAMPLE.TEST", 18u));
    CHECK(test, posting_values_same_email("a@b", 3u, "A@B", 3u));
    CHECK(test, !posting_values_same_email("a@", 2u, "A@", 2u));
    CHECK(test, posting_values_same_email(left, 64u, right, 64u));
    CHECK(test, !posting_values_same_email(left, 65u, right, 65u));
    CHECK(test, !posting_values_same_email("owner@example.test", 18u, "owner@example.tesx", 18u));
    CHECK(test, !posting_values_same_email("owner@example.test", 18u, "owner@example.test", 17u));
}

static void t_posting_values_want_section_edges(ctest_t *test) {
    CHECK(test, posting_values_want_section(0u, 3u));
    CHECK(test, posting_values_want_section(3u, 3u));
    CHECK(test, !posting_values_want_section(2u, 3u));
    CHECK(test, !posting_values_want_section(5u, 1u));
}

static void t_posting_values_owner_len_ok_edges(ctest_t *test) {
    const uint8_t valid[4] = {3u, 64u, 0u, 1u};
    const uint8_t invalid[4] = {2u, 65u, 0u, 0u};
    CHECK(test, posting_values_owner_len_ok(2u, valid, 0u));
    CHECK(test, posting_values_owner_len_ok(2u, valid, 1u));
    CHECK(test, posting_values_owner_len_ok(2u, valid, 2u));
    CHECK(test, !posting_values_owner_len_ok(2u, valid, 3u));
    CHECK(test, !posting_values_owner_len_ok(2u, invalid, 0u));
    CHECK(test, !posting_values_owner_len_ok(2u, invalid, 1u));
    CHECK(test, posting_values_owner_len_ok(2u, invalid, 2u));
    CHECK(test, posting_values_owner_len_ok(2u, invalid, 3u));
}

static void t_posting_values_ticket_valid_edges(ctest_t *test) {
    call_request event = {0};
    event.ticket.caller = 1u;
    CHECK(test, posting_values_ticket_valid(&event));
    event.ticket.tool = 159u;
    CHECK(test, posting_values_ticket_valid(&event));
    event.ticket.tool = 160u;
    CHECK(test, !posting_values_ticket_valid(&event));
    event.ticket.tool = 0u;
    event.ticket.reserved = 1u;
    CHECK(test, !posting_values_ticket_valid(&event));
    event.ticket.reserved = 0u;
    event.ticket.caller = 0u;
    CHECK(test, !posting_values_ticket_valid(&event));
    event.ticket.caller = 3u;
    CHECK(test, posting_values_ticket_valid(&event));
    event.ticket.caller = 4u;
    CHECK(test, !posting_values_ticket_valid(&event));
    event.ticket.caller = 1u;
    event.args_bytes = 65472u;
    CHECK(test, posting_values_ticket_valid(&event));
    event.args_bytes = 65473u;
    CHECK(test, !posting_values_ticket_valid(&event));
}

CTEST_SUITE("posting_values",
            {"all_zero_boundary", t_posting_values_all_zero_boundary},
            {"narrow_u8_boundary", t_posting_values_narrow_u8_boundary},
            {"narrow_u16_boundary", t_posting_values_narrow_u16_boundary},
            {"narrow_u32_boundary", t_posting_values_narrow_u32_boundary},
            {"narrow_i32_boundary", t_posting_values_narrow_i32_boundary},
            {"valid_name_edges", t_posting_values_valid_name_edges},
            {"valid_lang_edges", t_posting_values_valid_lang_edges},
            {"valid_https_url_edges", t_posting_values_valid_https_url_edges},
            {"valid_https_url_refused", t_posting_values_valid_https_url_refused},
            {"valid_route_val_edges", t_posting_values_valid_route_val_edges},
            {"valid_term_text_edges", t_posting_values_valid_term_text_edges},
            {"valid_term_text_refused", t_posting_values_valid_term_text_refused},
            {"parse_hex_id_edges", t_posting_values_parse_hex_id_edges},
            {"hash_bytes_digest", t_posting_values_hash_bytes_digest},
            {"zone_valid_edges", t_posting_values_zone_valid_edges},
            {"zone_valid_refused", t_posting_values_zone_valid_refused},
            {"same_email_edges", t_posting_values_same_email_edges},
            {"want_section_edges", t_posting_values_want_section_edges},
            {"owner_len_ok_edges", t_posting_values_owner_len_ok_edges},
            {"ticket_valid_edges", t_posting_values_ticket_valid_edges})
