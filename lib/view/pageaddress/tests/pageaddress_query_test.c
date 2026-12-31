#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageaddress/tests/kit.h"

static void t_two_names_keep_their_order_and_their_bytes(ctest_t *test) {
    pageaddress address;
    CHECK(test, address_kit_reads("/edit/loan?from=/loan/2026-12-26,pick=shelf_plan", &address));
    CHECK_EQ_U64(test, address.named_count, 2);
    CHECK_EQ_U64(test, address.named[0].name, PAGEADDRESS_FROM);
    CHECK(test, address_kit_value_is(address.named[0].value, "/loan/2026-12-26"));
    CHECK_EQ_U64(test, address.named[1].name, PAGEADDRESS_PICK);
    CHECK(test, address_kit_value_is(address.named[1].value, "shelf_plan"));
    CHECK(test, address_kit_round_trip("/edit/loan?pick=shelf_plan,from=/loan/2026-12-26"));
}

static void t_every_name_is_read_and_written(ctest_t *test) {
    static const char *const good[] = {"/loans?after=b3.A.b_c-9", "/edit/loan?try=16", "/cafe?part=2", "/question/0123456789abcdef0123456789abcdef?on=A.1",
                                       "/further?night=2026-12-26", "/further?month=2026-12", "/further?span=week", "/further?span=month",
                                       "/further?span=last_month,on=1", "/edit/loan?pick=restock_2", "/choose/0123456789abcdef0123456789abcdef/x?after=a.1",
                                       "/edit/loan?try=16.before", "/edit/loan?try=0", "/edit/loan?try=abc", "/edit/loan?try=1x", "/edit/loan?try=99999999999",
                                       "/edit/loan?try=16.", "/edit/loan?try=0.before", "/edit/loan?try=16.after", "/edit/loan?try=.before",
                                       "/edit/loan?try=11111111111111111111111111111111111111111111111111111111111111111"};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK(test, address_kit_round_trip(good[index]));
}

static void t_a_value_outside_its_rule_is_refused(ctest_t *test) {
    static const char *const bad[] = {"/loans?after=b3", "/loans?after=B.1", "/loans?after=b.", "/loans?after=b.a b",
                                      "/edit/loan?try=", "/cafe?part=x", "/further?span=year", "/further?night=2019-01-01",
                                      "/further?month=2026-13", "/further?on=", "/edit/loan?pick=a__b", "/edit/loan?from=night",
                                      "/edit/loan?from=/nowhere", "/edit/loan?from=/loans?after=b.1",
                                      "/edit/loan?try=-1", "/edit/loan?try=1-2", "/edit/loan?try=1 2", "/edit/loan?try=1/2"};
    pageaddress address;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !address_kit_reads(bad[index], &address));
}

static void t_a_name_the_page_does_not_take_is_refused(ctest_t *test) {
    pageaddress address;
    CHECK(test, !address_kit_reads("/loan/2026-12-26/seal?after=b.1", &address));
    CHECK(test, !address_kit_reads("/loans?part=2", &address));
    CHECK(test, !address_kit_reads("/loans?unknown=2", &address));
    CHECK(test, !address_kit_reads("/loans?after", &address));
}

static void t_at_most_two_names_each_once(ctest_t *test) {
    pageaddress address;
    CHECK(test, address_kit_reads("/further?on=1,part=2", &address));
    CHECK(test, !address_kit_reads("/further?on=1,part=2,span=week", &address));
    CHECK(test, !address_kit_reads("/further?on=1,on=2", &address));
    CHECK(test, !address_kit_reads("/further?on=1,", &address));
    CHECK(test, !address_kit_reads("/further?on=1&part=2", &address));
}

static const char *row_id_of(size_t bytes) {
    static char text[128];
    static char identity[80];
    memset(identity, 'a', sizeof identity);
    identity[bytes] = '\0';
    int written = snprintf(text, sizeof text, "/loans?after=b.%s", identity);
    return written > 0 ? text : "";
}

static void t_a_row_id_has_at_most_64_bytes(ctest_t *test) {
    pageaddress address;
    CHECK(test, address_kit_reads(row_id_of(64), &address));
    CHECK(test, !address_kit_reads(row_id_of(65), &address));
}

static void t_after_is_a_key_and_a_row_joined_by_a_dot(ctest_t *test) {
    static const char *const good[] = {"/loans?after=b.1", "/loans?after=b_2.A-1", "/loans?after=b.1.2",
                                       "/loans?after=abcdefghijklmnopqrstuvwx.1"};
    static const char *const bad[] = {"/loans?after=", "/loans?after=b", "/loans?after=.", "/loans?after=.1", "/loans?after=b.",
                                      "/loans?after=2b.1", "/loans?after=_b.1", "/loans?after=b-c.1", "/loans?after=b__c.1",
                                      "/loans?after=bC.1", "/loans?after=b.1/2", "/loans?after=abcdefghijklmnopqrstuvwxy.1"};
    pageaddress address;
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK(test, address_kit_round_trip(good[index]));
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !address_kit_reads(bad[index], &address));
}

static pageaddress_row long_rows[2];
static char long_pattern[160];
static char long_text[200];

static void long_table(size_t from_bytes) {
    memset(long_pattern, 'a', sizeof long_pattern);
    long_pattern[0] = '/';
    long_pattern[from_bytes] = '\0';
    long_rows[0] = (pageaddress_row){"long", long_pattern, NULL, "t", "h", 0, 0, {0}, NULL};
    long_rows[1] = (pageaddress_row){"page", "/p", NULL, "t", "h", 0, 1 << PAGEADDRESS_FROM, {0}, NULL};
}

static bool long_read(size_t from_bytes, pageaddress *address) {
    long_table(from_bytes);
    int written = snprintf(long_text, sizeof long_text, "/p?from=%s", long_pattern);
    return written > 0 && pageaddress_read(long_rows, 2, core_str_from_cstr(long_text), address);
}

static void t_the_whole_address_is_read_up_to_128_bytes(ctest_t *test) {
    pageaddress address;
    CHECK(test, long_read(120, &address));
    CHECK(test, !long_read(121, &address));
}

static bool long_write(size_t from_bytes, core_buf_t *written) {
    pageaddress address = {.row = &long_rows[1], .named_count = 1};
    long_table(from_bytes);
    address.named[0] = (pageaddress_named){.value = core_str_from_cstr(long_pattern), .name = PAGEADDRESS_FROM};
    return pageaddress_write(long_rows, 2, &address, written);
}

static void t_the_whole_address_is_written_up_to_128_bytes(ctest_t *test) {
    static char place[200];
    core_buf_t written;
    CHECK(test, core_buf_init(&written, place, sizeof place));
    CHECK(test, long_write(120, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 128);
    CHECK(test, core_buf_init(&written, place, sizeof place));
    CHECK(test, !long_write(121, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
}

static void t_a_row_id_has_only_these_signs(ctest_t *test) {
    static const char signs[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-";
    char longest[PAGEADDRESS_ROW_ID_BYTES + 2] = {0};
    for (int sign = 1; sign < 256; sign++) {
        char letter = (char)sign;
        CHECK_EQ_U64(test, pageaddress_row_id_fits((core_str_t){&letter, 1}), strchr(signs, sign) != NULL);
    }
    memset(longest, 'a', PAGEADDRESS_ROW_ID_BYTES);
    CHECK(test, pageaddress_row_id_fits(core_str_from_cstr(longest)) && !pageaddress_row_id_fits(core_str_from_cstr("")));
    longest[PAGEADDRESS_ROW_ID_BYTES] = 'a';
    CHECK(test, !pageaddress_row_id_fits(core_str_from_cstr(longest)));
}

CTEST_SUITE("pageaddress_query",
    { "a_row_id_has_only_these_signs", t_a_row_id_has_only_these_signs },
    { "two_names_keep_their_order_and_their_bytes", t_two_names_keep_their_order_and_their_bytes },
    { "every_name_is_read_and_written", t_every_name_is_read_and_written },
    { "a_value_outside_its_rule_is_refused", t_a_value_outside_its_rule_is_refused },
    { "a_name_the_page_does_not_take_is_refused", t_a_name_the_page_does_not_take_is_refused },
    { "at_most_two_names_each_once", t_at_most_two_names_each_once },
    { "after_is_a_key_and_a_row_joined_by_a_dot", t_after_is_a_key_and_a_row_joined_by_a_dot },
    { "a_row_id_has_at_most_64_bytes", t_a_row_id_has_at_most_64_bytes },
    { "the_whole_address_is_read_up_to_128_bytes", t_the_whole_address_is_read_up_to_128_bytes },
    { "the_whole_address_is_written_up_to_128_bytes", t_the_whole_address_is_written_up_to_128_bytes })
