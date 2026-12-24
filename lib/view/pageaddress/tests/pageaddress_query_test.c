#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageaddress/tests/kit.h"

static void t_two_names_keep_their_order_and_their_bytes(ctest_t *test) {
    pageaddress address;
    CHECK(test, address_kit_reads("/change/night?from=/night/2026-12-26,pick=night_plan", &address));
    CHECK_EQ_U64(test, address.named_count, 2);
    CHECK_EQ_U64(test, address.named[0].name, PAGEADDRESS_FROM);
    CHECK(test, address_kit_value_is(address.named[0].value, "/night/2026-12-26"));
    CHECK_EQ_U64(test, address.named[1].name, PAGEADDRESS_PICK);
    CHECK(test, address_kit_value_is(address.named[1].value, "night_plan"));
    CHECK(test, address_kit_round_trip("/change/night?pick=night_plan,from=/night/2026-12-26"));
}

static void t_every_name_is_read_and_written(ctest_t *test) {
    static const char *const good[] = {"/nights?after=b3.A.b_c-9", "/change/night?try=16", "/bar?part=2", "/ask/0123456789abcdef0123456789abcdef?on=A.1",
                                       "/more?night=2026-12-26", "/more?month=2026-12", "/more?span=week", "/more?span=month",
                                       "/more?span=last_month,on=1", "/change/night?pick=restock_2", "/pick/0123456789abcdef0123456789abcdef/x?after=a.1"};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK(test, address_kit_round_trip(good[index]));
}

static void t_a_value_outside_its_rule_is_refused(ctest_t *test) {
    static const char *const bad[] = {"/nights?after=b3", "/nights?after=B.1", "/nights?after=b.", "/nights?after=b.a b",
                                      "/change/night?try=0", "/bar?part=x", "/more?span=year", "/more?night=2019-01-01",
                                      "/more?month=2026-13", "/more?on=", "/change/night?pick=a__b", "/change/night?from=night",
                                      "/change/night?from=/nowhere", "/change/night?from=/nights?after=b.1"};
    pageaddress address;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !address_kit_reads(bad[index], &address));
}

static void t_a_name_the_page_does_not_take_is_refused(ctest_t *test) {
    pageaddress address;
    CHECK(test, !address_kit_reads("/night/2026-12-26/close?after=b.1", &address));
    CHECK(test, !address_kit_reads("/nights?part=2", &address));
    CHECK(test, !address_kit_reads("/nights?unknown=2", &address));
    CHECK(test, !address_kit_reads("/nights?after", &address));
}

static void t_at_most_two_names_each_once(ctest_t *test) {
    pageaddress address;
    CHECK(test, address_kit_reads("/more?on=1,part=2", &address));
    CHECK(test, !address_kit_reads("/more?on=1,part=2,span=week", &address));
    CHECK(test, !address_kit_reads("/more?on=1,on=2", &address));
    CHECK(test, !address_kit_reads("/more?on=1,", &address));
    CHECK(test, !address_kit_reads("/more?on=1&part=2", &address));
}

static const char *row_id_of(size_t bytes) {
    static char text[128];
    static char identity[80];
    memset(identity, 'a', sizeof identity);
    identity[bytes] = '\0';
    int written = snprintf(text, sizeof text, "/nights?after=b.%s", identity);
    return written > 0 ? text : "";
}

static void t_a_row_id_has_at_most_64_bytes(ctest_t *test) {
    pageaddress address;
    CHECK(test, address_kit_reads(row_id_of(64), &address));
    CHECK(test, !address_kit_reads(row_id_of(65), &address));
}

static void t_the_path_of_from_has_at_most_128_bytes(ctest_t *test) {
    static char pattern[160];
    static char text[200];
    static pageaddress_row rows[2];
    pageaddress address;
    memset(pattern, 'a', sizeof pattern);
    pattern[0] = '/';
    pattern[128] = '\0';
    rows[0] = (pageaddress_row){"long", pattern, NULL, "t", "h", 0, 0};
    rows[1] = (pageaddress_row){"page", "/p", NULL, "t", "h", 0, 1 << PAGEADDRESS_FROM};
    CHECK(test, snprintf(text, sizeof text, "/p?from=%s", pattern) > 0);
    CHECK(test, pageaddress_read(rows, 2, core_str_from_cstr(text), &address));
    pattern[128] = 'a';
    pattern[129] = '\0';
    CHECK(test, snprintf(text, sizeof text, "/p?from=%s", pattern) > 0);
    CHECK(test, !pageaddress_read(rows, 2, core_str_from_cstr(text), &address));
}

CTEST_SUITE("pageaddress_query",
    { "two_names_keep_their_order_and_their_bytes", t_two_names_keep_their_order_and_their_bytes },
    { "every_name_is_read_and_written", t_every_name_is_read_and_written },
    { "a_value_outside_its_rule_is_refused", t_a_value_outside_its_rule_is_refused },
    { "a_name_the_page_does_not_take_is_refused", t_a_name_the_page_does_not_take_is_refused },
    { "at_most_two_names_each_once", t_at_most_two_names_each_once },
    { "a_row_id_has_at_most_64_bytes", t_a_row_id_has_at_most_64_bytes },
    { "the_path_of_from_has_at_most_128_bytes", t_the_path_of_from_has_at_most_128_bytes })
