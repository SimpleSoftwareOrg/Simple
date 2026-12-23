#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/tlshello/tests/tlshello_kit.h"
#include "lib/fmt/tlshello/tlshello.h"

static tlskit_buf g_body_entries;
static tlskit_buf g_body_exts;
static tlskit_buf g_body_msg;
static tlskit_buf g_body_wire;
static tlshello_facts g_body_facts;
static char g_body_name[300];

static tlshello_result run_exts(const tlskit_buf *exts) {
    tlskit_build_ext_hello(&g_body_msg, exts);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    return tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts);
}

static tlshello_result run_name(const char *name, size_t name_len) {
    tlskit_build_simple(&g_body_msg, name, name_len, 0u);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    return tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts);
}

static void write_u16_at(unsigned char *buf, size_t pos, uint16_t val) {
    buf[pos] = (unsigned char)((val >> 8u) & 0xFFu);
    buf[pos + 1u] = (unsigned char)(val & 0xFFu);
}

static void test_no_extension_block_no_name(ctest_t *test) {
    tlskit_reset(&g_body_msg);
    tlskit_push_hello_head(&g_body_msg, 41u);
    tlskit_push_hello_fixed(&g_body_msg, 0u, 2u, 1u);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_NO_NAME);
}

static void test_no_server_name_cases(ctest_t *test) {
    static const unsigned char dummy[4] = {1u, 2u, 3u, 4u};
    tlskit_reset(&g_body_exts);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_NO_NAME);
    tlskit_push_ext(&g_body_exts, 23u, dummy, sizeof dummy);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_NO_NAME);
    tlskit_reset(&g_body_entries);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_NO_NAME);
}

static void test_empty_name_and_other_entry_type(ctest_t *test) {
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 0u, "", 0u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_NO_NAME);
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 1u, "shop.example", 12u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_NO_NAME);
}

static void test_two_sni_extensions(ctest_t *test) {
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 0u, "shop.example", 12u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_TWO_NAMES);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    tlskit_push_ext(&g_body_exts, 0u, NULL, 0u);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_TWO_NAMES);
}

static void test_two_sni_entries_in_one_list(ctest_t *test) {
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 0u, "shop.example", 12u);
    tlskit_push_sni_entry(&g_body_entries, 0u, "news.example", 12u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_TWO_NAMES);
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 0u, "shop.example", 12u);
    tlskit_push_sni_entry(&g_body_entries, 1u, "other", 5u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_TWO_NAMES);
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 1u, "other", 5u);
    tlskit_push_sni_entry(&g_body_entries, 0u, "shop.example", 12u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_TWO_NAMES);
}

static void test_case_fold_and_asks(ctest_t *test) {
    CHECK_EQ_I64(test, run_name("Shop.Example", 12u), TLSHELLO_READY);
    CHECK_EQ_MEM(test, g_body_facts.name, g_body_facts.name_len, "Shop.Example", 12u);
    CHECK_EQ_U64(test, g_body_facts.name[12], 0u);
    CHECK(test, tlshello_asks(&g_body_facts, core_str_from_cstr("shop.example")));
    CHECK(test, tlshello_asks(&g_body_facts, core_str_from_cstr("SHOP.EXAMPLE")));
    CHECK(test, tlshello_asks(&g_body_facts, core_str_from_cstr("Shop.Example")));
    CHECK(test, !tlshello_asks(&g_body_facts, core_str_from_cstr("shop.example.")));
    CHECK(test, !tlshello_asks(&g_body_facts, core_str_from_cstr("")));
    CHECK(test, !tlshello_asks(&g_body_facts, core_str_from_cstr("shop.example.org")));
    CHECK(test, !tlshello_asks(&g_body_facts, core_str_from_cstr("shop.exampl")));
    CHECK(test, !tlshello_asks(&g_body_facts, core_str_from_cstr("other.example")));
}

static void test_bad_names(ctest_t *test) {
    static const char *const bad_list[] = {
        "shop.example.",
        ".shop.example",
        "shop..example",
        "192.0.2.7",
        "[2001:db8::7]",
        "shop example",
        "12345",
        "shop_example"
    };
    size_t idx;
    for (idx = 0; idx < sizeof bad_list / sizeof bad_list[0]; idx++) {
        CHECK_EQ_I64(test, run_name(bad_list[idx], strlen(bad_list[idx])), TLSHELLO_REFUSED);
        CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BAD_NAME);
        CHECK(test, !tlshello_asks(&g_body_facts, core_str_from_cstr(bad_list[idx])));
    }
    CHECK_EQ_I64(test, run_name("shop\0bad.example", 16u), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BAD_NAME);
}

static void test_name_length_253_and_254(ctest_t *test) {
    memset(g_body_name, 'a', 254u);
    g_body_name[60] = '.';
    g_body_name[120] = '-';
    g_body_name[180] = '9';
    g_body_name[253] = '\0';
    CHECK_EQ_I64(test, run_name(g_body_name, 253u), TLSHELLO_READY);
    CHECK_EQ_U64(test, g_body_facts.name_len, 253u);
    CHECK_EQ_U64(test, g_body_facts.name[253], 0u);
    CHECK(test, tlshello_asks(&g_body_facts, (core_str_t){g_body_name, 253u}));
    g_body_name[253] = 'b';
    CHECK_EQ_I64(test, run_name(g_body_name, 254u), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BAD_NAME);
}

static void test_encrypted_extensions_fact_only(ctest_t *test) {
    static const unsigned char decoy[2] = {0xAAu, 0xBBu};
    tlskit_reset(&g_body_entries);
    tlskit_push_sni_entry(&g_body_entries, 0u, "shop.example", 12u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_READY);
    CHECK_EQ_U64(test, g_body_facts.encrypted, 0u);
    tlskit_push_ext(&g_body_exts, 65037u, decoy, sizeof decoy);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_READY);
    CHECK_EQ_U64(test, g_body_facts.encrypted, 1u);
    CHECK_EQ_MEM(test, g_body_facts.name, g_body_facts.name_len, "shop.example", 12u);
    tlskit_reset(&g_body_exts);
    tlskit_push_sni_ext(&g_body_exts, &g_body_entries);
    tlskit_push_ext(&g_body_exts, 65486u, decoy, sizeof decoy);
    CHECK_EQ_I64(test, run_exts(&g_body_exts), TLSHELLO_READY);
    CHECK_EQ_U64(test, g_body_facts.encrypted, 1u);
    CHECK_EQ_MEM(test, g_body_facts.name, g_body_facts.name_len, "shop.example", 12u);
}

static void test_inner_lengths_record_and_hs(ctest_t *test) {
    tlskit_build_simple(&g_body_msg, "shop.example", 12u, 0u);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    write_u16_at(g_body_wire.data, 3u, (uint16_t)((g_body_msg.len + 1u) & UINT16_MAX));
    tlskit_push_byte(&g_body_wire, 0u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    g_body_wire.data[8] = (unsigned char)(g_body_wire.data[8] - 1u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    write_u16_at(g_body_wire.data, 3u, (uint16_t)((g_body_msg.len + 1u) & UINT16_MAX));
    g_body_wire.data[8] = (unsigned char)(g_body_wire.data[8] + 1u);
    tlskit_push_byte(&g_body_wire, 0u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
}

static void test_inner_lengths_sid_cipher_comp(ctest_t *test) {
    tlskit_build_simple(&g_body_msg, "shop.example", 12u, 0u);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    g_body_wire.data[43] = 33u;
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    g_body_wire.data[43] = 1u;
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    write_u16_at(g_body_wire.data, 44u, 3u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    write_u16_at(g_body_wire.data, 44u, 0u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    g_body_wire.data[48] = 0u;
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    g_body_wire.data[48] = 2u;
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
}

static void check_delta_broken(ctest_t *test, size_t offset, int is_u16) {
    tlskit_build_simple(&g_body_msg, "shop.example", 12u, 0u);
    tlskit_wrap_one(&g_body_wire, &g_body_msg, 1u);
    if (is_u16 != 0) {
        uint16_t orig = (uint16_t)(((uint32_t)g_body_wire.data[offset] << 8u) | g_body_wire.data[offset + 1u]);
        write_u16_at(g_body_wire.data, offset, (uint16_t)((orig + 1u) & UINT16_MAX));
        CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
        CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
        write_u16_at(g_body_wire.data, offset, (uint16_t)((orig - 1u) & UINT16_MAX));
        CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
        CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
        return;
    }
    g_body_wire.data[offset] = (unsigned char)(g_body_wire.data[offset] + 1u);
    CHECK_EQ_I64(test, tlshello_read(g_body_wire.data, g_body_wire.len, &g_body_facts), TLSHELLO_REFUSED);
    CHECK_EQ_U64(test, g_body_facts.why, TLSHELLO_WHY_BROKEN);
}

static void test_inner_lengths_ext_and_sni(ctest_t *test) {
    check_delta_broken(test, 50u, 1);
    check_delta_broken(test, 54u, 1);
    check_delta_broken(test, 56u, 1);
    check_delta_broken(test, 59u, 1);
    check_delta_broken(test, 43u, 0);
}

CTEST_SUITE("tlshello_body",
    {"no_extension_block_no_name", test_no_extension_block_no_name},
    {"no_server_name_cases", test_no_server_name_cases},
    {"empty_name_and_other_entry_type", test_empty_name_and_other_entry_type},
    {"two_sni_extensions", test_two_sni_extensions},
    {"two_sni_entries_in_one_list", test_two_sni_entries_in_one_list},
    {"case_fold_and_asks", test_case_fold_and_asks},
    {"bad_names", test_bad_names},
    {"name_length_253_and_254", test_name_length_253_and_254},
    {"encrypted_extensions_fact_only", test_encrypted_extensions_fact_only},
    {"inner_lengths_record_and_hs", test_inner_lengths_record_and_hs},
    {"inner_lengths_sid_cipher_comp", test_inner_lengths_sid_cipher_comp},
    {"inner_lengths_ext_and_sni", test_inner_lengths_ext_and_sni})
