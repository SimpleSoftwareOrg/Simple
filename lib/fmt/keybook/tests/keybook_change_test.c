#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/tests/keybook_bench.h"

static const uint8_t salt[32] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
                                 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31};

static void open_book(ctest_t *test) { CHECK_EQ_I64(test, keybook_new(keybook_bench_book(), salt), KEYBOOK_OK); }

static keybook_fact facts_of(const char *name) {
    keybook_fact fact;
    if (keybook_facts(keybook_bench_book(), core_str_from_cstr(name), &fact) != KEYBOOK_OK) {
        memset(&fact, 0, sizeof fact);
    }
    return fact;
}

static void t_a_set_value_is_read_back_with_its_facts(ctest_t *test) {
    open_book(test);
    CHECK(test, !keybook_holds(keybook_bench_book(), core_str_from_cstr("DEMO_TOKEN")));
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK(test, keybook_bench_value_is("DEMO_TOKEN", "invented-one"));
    keybook_fact fact = facts_of("DEMO_TOKEN");
    CHECK(test, fact.set && !fact.has_previous);
    CHECK_EQ_U64(test, fact.person, 7);
    CHECK_EQ_U64(test, fact.seconds, 1000);
    CHECK_EQ_U64(test, fact.change, 1);
    CHECK_EQ_U64(test, fact.source, 1);
}

static void t_set_set_back_back_exchanges_the_two_values(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-two"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK(test, keybook_bench_value_is("DEMO_TOKEN", "invented-one"));
    CHECK_EQ_U64(test, facts_of("DEMO_TOKEN").person, 8);
    CHECK_EQ_U64(test, facts_of("DEMO_TOKEN").change, 3);
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK(test, keybook_bench_value_is("DEMO_TOKEN", "invented-two"));
    CHECK_EQ_U64(test, facts_of("DEMO_TOKEN").change, 4);
    CHECK(test, facts_of("DEMO_TOKEN").has_previous);
}

static void t_back_needs_a_name_and_a_previous_value(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_ABSENT);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_NO_PREVIOUS);
    CHECK_EQ_U64(test, keybook_bench_book()->changes, 1);
}

static void t_remove_keeps_the_row_and_set_fills_it_again(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_remove("DEMO_TOKEN"), KEYBOOK_ABSENT);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_remove("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK(test, keybook_holds(keybook_bench_book(), core_str_from_cstr("DEMO_TOKEN")));
    CHECK(test, keybook_value(keybook_bench_book(), core_str_from_cstr("DEMO_TOKEN")).ptr == NULL);
    keybook_fact fact = facts_of("DEMO_TOKEN");
    CHECK(test, !fact.set && !fact.has_previous);
    CHECK_EQ_U64(test, fact.person, 9);
    CHECK_EQ_U64(test, fact.seconds, 3000);
    CHECK_EQ_U64(test, fact.change, 2);
    CHECK_EQ_I64(test, keybook_bench_remove("DEMO_TOKEN"), KEYBOOK_SAME);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-two"), KEYBOOK_OK);
    CHECK(test, facts_of("DEMO_TOKEN").set && !facts_of("DEMO_TOKEN").has_previous);
    CHECK_EQ_U64(test, keybook_bench_book()->count, 1);
}

static void t_the_current_value_again_changes_nothing(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-two"), KEYBOOK_OK);
    *keybook_bench_other() = *keybook_bench_book();
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-two"), KEYBOOK_SAME);
    CHECK(test, memcmp(keybook_bench_other(), keybook_bench_book(), sizeof(keybook)) == 0);
}

static void t_a_value_can_be_taken_from_another_key_of_the_book(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("OTHER_TOKEN", "invented-two"), KEYBOOK_OK);
    keybook_by by = keybook_bench_by(7, 1000);
    core_str_t other = keybook_value(keybook_bench_book(), core_str_from_cstr("OTHER_TOKEN"));
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), core_str_from_cstr("DEMO_TOKEN"), other, &by), KEYBOOK_OK);
    CHECK(test, keybook_bench_value_is("DEMO_TOKEN", "invented-two"));
    CHECK(test, keybook_bench_value_is("OTHER_TOKEN", "invented-two"));
}

static void t_the_previous_value_can_be_set_from_the_book_itself(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-second"), KEYBOOK_OK);
    const keybook_slot *previous = &keybook_bench_book()->rows[0].previous;
    keybook_by by = keybook_bench_by(7, 1000);
    core_str_t own = {previous->bytes, previous->stamp.len};
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), core_str_from_cstr("DEMO_TOKEN"), own, &by), KEYBOOK_OK);
    CHECK(test, keybook_bench_value_is("DEMO_TOKEN", "invented-one"));
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK(test, keybook_bench_value_is("DEMO_TOKEN", "invented-second"));
}

static void t_a_value_holds_1024_bytes_and_1025_are_refused(ctest_t *test) {
    open_book(test);
    keybook_by by = keybook_bench_by(7, 1000);
    core_str_t name = core_str_from_cstr("DEMO_TOKEN");
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), name, keybook_bench_run('a', 1025), &by), KEYBOOK_BAD_VALUE);
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), name, keybook_bench_run('a', 0), &by), KEYBOOK_BAD_VALUE);
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), name, (core_str_t){NULL, 4}, &by), KEYBOOK_BAD_VALUE);
    CHECK_EQ_U64(test, keybook_bench_book()->count, 0);
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), name, keybook_bench_run('a', 1024), &by), KEYBOOK_OK);
    CHECK_EQ_U64(test, keybook_value(keybook_bench_book(), name).len, 1024);
}

static void t_the_33rd_name_is_refused_and_the_32nd_is_not(ctest_t *test) {
    open_book(test);
    for (uint32_t index = 0; index < 32; index++) {
        CHECK_EQ_I64(test, keybook_bench_set(keybook_bench_name(index), "invented"), KEYBOOK_OK);
    }
    *keybook_bench_other() = *keybook_bench_book();
    CHECK_EQ_I64(test, keybook_bench_set("KEY_32", "invented"), KEYBOOK_FULL);
    CHECK(test, memcmp(keybook_bench_other(), keybook_bench_book(), sizeof(keybook)) == 0);
    CHECK_EQ_I64(test, keybook_bench_set("KEY_31", "replaced"), KEYBOOK_OK);
}

static void t_a_name_follows_the_credentials_file_rule(ctest_t *test) {
    static const char *const bad[] = {"", "lower", "1KEY", "A=B", "A=1\nB", "A_HOSTS", "A-B", "A B"};
    open_book(test);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, keybook_bench_set(bad[index], "invented"), KEYBOOK_BAD_NAME);
    }
    keybook_by by = keybook_bench_by(7, 1000);
    core_str_t value = core_str_from_cstr("invented");
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), keybook_bench_run('N', 65), value, &by), KEYBOOK_BAD_NAME);
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), keybook_bench_run('N', 64), value, &by), KEYBOOK_OK);
}

static void t_a_counter_at_its_maximum_refuses_every_change(ctest_t *test) {
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-two"), KEYBOOK_OK);
    keybook_bench_book()->changes = UINT64_MAX;
    *keybook_bench_other() = *keybook_bench_book();
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-new"), KEYBOOK_SPENT);
    CHECK_EQ_I64(test, keybook_bench_set("OTHER_TOKEN", "invented-new"), KEYBOOK_SPENT);
    CHECK_EQ_I64(test, keybook_bench_back("DEMO_TOKEN"), KEYBOOK_SPENT);
    CHECK_EQ_I64(test, keybook_bench_remove("DEMO_TOKEN"), KEYBOOK_SPENT);
    CHECK(test, memcmp(keybook_bench_other(), keybook_bench_book(), sizeof(keybook)) == 0);
}

static void t_the_last_counter_value_is_used(ctest_t *test) {
    open_book(test);
    keybook_bench_book()->changes = UINT64_MAX - 1u;
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented"), KEYBOOK_OK);
    CHECK_EQ_U64(test, facts_of("DEMO_TOKEN").change, UINT64_MAX);
}

static void t_missing_arguments_and_unknown_sources_are_refused(ctest_t *test) {
    open_book(test);
    keybook_by nobody = {7, 1000, KEYBOOK_SOURCE_NONE};
    core_str_t name = core_str_from_cstr("DEMO_TOKEN");
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), name, name, &nobody), KEYBOOK_BAD_ARG);
    CHECK_EQ_I64(test, keybook_set(NULL, name, name, &nobody), KEYBOOK_BAD_ARG);
    CHECK_EQ_I64(test, keybook_back(keybook_bench_book(), name, NULL), KEYBOOK_BAD_ARG);
    CHECK_EQ_I64(test, keybook_remove(keybook_bench_book(), name, &nobody), KEYBOOK_BAD_ARG);
    CHECK_EQ_I64(test, keybook_new(keybook_bench_book(), NULL), KEYBOOK_BAD_ARG);
    CHECK_EQ_I64(test, keybook_facts(keybook_bench_book(), name, NULL), KEYBOOK_BAD_ARG);
    CHECK(test, keybook_value(NULL, name).ptr == NULL);
}

static void t_a_server_renewal_is_recorded_as_such(ctest_t *test) {
    open_book(test);
    keybook_by server = {0, 4000, KEYBOOK_SOURCE_SERVER};
    core_str_t name = core_str_from_cstr("DEMO_TOKEN");
    CHECK_EQ_I64(test, keybook_set(keybook_bench_book(), name, name, &server), KEYBOOK_OK);
    CHECK_EQ_U64(test, facts_of("DEMO_TOKEN").source, 2);
}

static bool fingerprint_is(const char *name, const uint8_t want[8]) {
    return memcmp(facts_of(name).fingerprint, want, 8) == 0;
}

static void t_the_fingerprint_depends_on_salt_name_and_value(ctest_t *test) {
    static const uint8_t first[8] = {0xb0, 0x2d, 0x1d, 0x95, 0x81, 0x17, 0xe4, 0xb1};
    static const uint8_t renamed[8] = {0x4c, 0xb8, 0x65, 0x29, 0x6b, 0x5c, 0x63, 0x6a};
    static const uint8_t salted[8] = {0xf5, 0x57, 0x80, 0xf3, 0xc4, 0x6b, 0x2a, 0xba};
    static const uint8_t none[8] = {0};
    uint8_t other_salt[32];
    for (size_t index = 0; index < sizeof other_salt; index++) {
        other_salt[index] = (uint8_t)(index + 1u);
    }
    open_book(test);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-value-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("OTHER_TOKEN", "invented-value-one"), KEYBOOK_OK);
    CHECK(test, fingerprint_is("DEMO_TOKEN", first) && fingerprint_is("OTHER_TOKEN", renamed));
    CHECK_EQ_I64(test, keybook_bench_remove("DEMO_TOKEN"), KEYBOOK_OK);
    CHECK(test, fingerprint_is("DEMO_TOKEN", none));
    CHECK_EQ_I64(test, keybook_new(keybook_bench_book(), other_salt), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-value-one"), KEYBOOK_OK);
    CHECK(test, fingerprint_is("DEMO_TOKEN", salted));
}

CTEST_SUITE("keybook_change",
    {"a_set_value_is_read_back_with_its_facts", t_a_set_value_is_read_back_with_its_facts},
    {"set_set_back_back_exchanges_the_two_values", t_set_set_back_back_exchanges_the_two_values},
    {"back_needs_a_name_and_a_previous_value", t_back_needs_a_name_and_a_previous_value},
    {"remove_keeps_the_row_and_set_fills_it_again", t_remove_keeps_the_row_and_set_fills_it_again},
    {"the_current_value_again_changes_nothing", t_the_current_value_again_changes_nothing},
    {"a_value_can_be_taken_from_another_key_of_the_book", t_a_value_can_be_taken_from_another_key_of_the_book},
    {"the_previous_value_can_be_set_from_the_book_itself", t_the_previous_value_can_be_set_from_the_book_itself},
    {"a_value_holds_1024_bytes_and_1025_are_refused", t_a_value_holds_1024_bytes_and_1025_are_refused},
    {"the_33rd_name_is_refused_and_the_32nd_is_not", t_the_33rd_name_is_refused_and_the_32nd_is_not},
    {"a_name_follows_the_credentials_file_rule", t_a_name_follows_the_credentials_file_rule},
    {"a_counter_at_its_maximum_refuses_every_change", t_a_counter_at_its_maximum_refuses_every_change},
    {"the_last_counter_value_is_used", t_the_last_counter_value_is_used},
    {"missing_arguments_and_unknown_sources_are_refused", t_missing_arguments_and_unknown_sources_are_refused},
    {"a_server_renewal_is_recorded_as_such", t_a_server_renewal_is_recorded_as_such},
    {"the_fingerprint_depends_on_salt_name_and_value", t_the_fingerprint_depends_on_salt_name_and_value})
