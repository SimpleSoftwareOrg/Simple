#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "tools/outsidemark/outsidemark.h"

static outsidemark_sets test_sets;

static void outsidemark_setup(outsidemark_sets *sets) {
    outsidemark_sets_init(sets);
    (void)outsidemark_sets_add(sets, "factory");
    (void)outsidemark_sets_add(sets, "papers");
    (void)outsidemark_sets_add(sets, "keys-1");
}

static outsidemark_rc outsidemark_parse_cstr(const outsidemark_sets *sets, const char *line, outsidemark_result *result) {
    return outsidemark_read(sets, line, strlen(line), result);
}

static void t_valid_ok_failed_and_open_lines(ctest_t *test) {
    outsidemark_result result;
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 100 2000 50 90 equal\n", &result), OUTSIDEMARK_OK);
    CHECK(test, resilience_outside_seen_sound(&result.seen));
    CHECK(test, memcmp(result.seen.set, "factory", 7) == 0);
    CHECK_EQ_I64(test, result.seen.taken_us, 100000000);
    CHECK_EQ_U64(test, result.seen.bytes, 2000);
    CHECK_EQ_I64(test, result.seen.oldest_us, 50000000);
    CHECK_EQ_I64(test, result.seen.restored_us, 90000000);
    CHECK_EQ_U64(test, result.seen.outcome, RESILIENCE_OUTSIDE_OK);
    CHECK_EQ_U64(test, result.seen.equal, RESILIENCE_RESTORE_EQUAL);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory failed 100 2000 50 90 differs", &result), OUTSIDEMARK_OK);
    CHECK_EQ_U64(test, result.seen.outcome, RESILIENCE_OUTSIDE_FAILED);
    CHECK_EQ_U64(test, result.seen.equal, RESILIENCE_RESTORE_DIFFERS);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 keys-1 open 0 0 0 0 none", &result), OUTSIDEMARK_OK);
    CHECK_EQ_U64(test, result.seen.outcome, RESILIENCE_OUTSIDE_OPEN);
    CHECK_EQ_U64(test, result.seen.equal, RESILIENCE_RESTORE_NEVER);
}

static void t_the_example_of_the_readme_reads_as_it_says(ctest_t *test) {
    outsidemark_result result;
    const char *line = "outside1 factory failed 1766678400 1048576 1764086400 1766592000 equal";
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, line, &result), OUTSIDEMARK_OK);
    CHECK_EQ_U64(test, result.seen.outcome, RESILIENCE_OUTSIDE_FAILED);
    CHECK_EQ_I64(test, result.seen.taken_us, 1766678400000000);
    CHECK_EQ_U64(test, result.seen.bytes, 1048576);
    CHECK_EQ_I64(test, result.seen.oldest_us, 1764086400000000);
    CHECK_EQ_I64(test, result.seen.restored_us, 1766592000000000);
    CHECK_EQ_U64(test, result.seen.equal, RESILIENCE_RESTORE_EQUAL);
}

static void t_an_unknown_set_is_refused_by_name(ctest_t *test) {
    outsidemark_result result;
    char message[64];
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 stranger ok 100 2000 50 0 none", &result),
                 OUTSIDEMARK_UNKNOWN_SET);
    CHECK_EQ_STR(test, result.bad_set, "stranger");
    CHECK(test, outsidemark_explain(&result, message, sizeof message) > 0);
    CHECK_EQ_STR(test, message, "unknown set: stranger");
}

static void t_set_name_rules_and_limits(ctest_t *test) {
    outsidemark_result result;
    outsidemark_sets_init(&test_sets);
    CHECK(test, outsidemark_sets_add(&test_sets, "abcdefghijklmnop"));
    CHECK(test, !outsidemark_sets_add(&test_sets, "abcdefghijklmnopq"));
    CHECK(test, !outsidemark_sets_add(&test_sets, "1abc"));
    CHECK(test, !outsidemark_sets_add(&test_sets, "Upper"));
    CHECK(test, !outsidemark_sets_add(&test_sets, "-lead"));
    CHECK(test, !outsidemark_sets_add(&test_sets, "bad_name"));
    CHECK(test, !outsidemark_sets_add(&test_sets, ""));
    CHECK(test, !outsidemark_sets_add(&test_sets, "abcdefghijklmnop"));
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 abcdefghijklmnop open 0 0 0 0 none", &result), OUTSIDEMARK_OK);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 abcdefghijklmnopq open 0 0 0 0 none", &result),
                 OUTSIDEMARK_BAD_SET);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 9bad open 0 0 0 0 none", &result), OUTSIDEMARK_BAD_SET);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 Bad open 0 0 0 0 none", &result), OUTSIDEMARK_BAD_SET);
}

static void t_bad_magic_fields_outcome_and_equal(ctest_t *test) {
    outsidemark_result result;
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "", &result), OUTSIDEMARK_EMPTY);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "\n", &result), OUTSIDEMARK_EMPTY);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside2 factory open 0 0 0 0 none", &result), OUTSIDEMARK_BAD_MAGIC);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory open 0 0 0 0", &result), OUTSIDEMARK_BAD_FIELDS);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1  factory open 0 0 0 0 none", &result), OUTSIDEMARK_BAD_FIELDS);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory open 0 0 0 0 none ", &result), OUTSIDEMARK_BAD_FIELDS);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory maybe 0 0 0 0 none", &result), OUTSIDEMARK_BAD_OUTCOME);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 10 20 5 9 same", &result), OUTSIDEMARK_BAD_EQUAL);
}

static void t_more_than_eight_fields_are_refused(ctest_t *test) {
    outsidemark_result result;
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory open 0 0 0 0 none 0", &result), OUTSIDEMARK_BAD_FIELDS);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory open 0 0 0 0 none 0 0 0 0 0 0 0 0 0", &result),
                 OUTSIDEMARK_BAD_FIELDS);
}

static void t_numbers_at_limit_and_overflow(ctest_t *test) {
    outsidemark_result result;
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 9223372036854 9223372036854775807 0 0 none", &result),
                 OUTSIDEMARK_OK);
    CHECK_EQ_I64(test, result.seen.taken_us, 9223372036854LL * 1000000LL);
    CHECK_EQ_U64(test, result.seen.bytes, INT64_MAX);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 9223372036855 1 0 0 none", &result),
                 OUTSIDEMARK_BAD_NUMBER);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 1 9223372036854775808 0 0 none", &result),
                 OUTSIDEMARK_BAD_NUMBER);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 01 1 0 0 none", &result), OUTSIDEMARK_BAD_NUMBER);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok -1 1 0 0 none", &result), OUTSIDEMARK_BAD_NUMBER);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok +1 1 0 0 none", &result), OUTSIDEMARK_BAD_NUMBER);
}

static void t_unsound_combinations_are_refused(ctest_t *test) {
    outsidemark_result result;
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 0 100 0 0 none", &result), OUTSIDEMARK_UNSOUND);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory open 10 0 0 0 none", &result), OUTSIDEMARK_UNSOUND);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory open 0 0 0 10 equal", &result), OUTSIDEMARK_UNSOUND);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 10 10 0 10 none", &result), OUTSIDEMARK_UNSOUND);
    CHECK_EQ_I64(test, outsidemark_parse_cstr(&test_sets, "outside1 factory ok 10 10 0 0 equal", &result), OUTSIDEMARK_UNSOUND);
}

static void t_line_length_at_limit_and_above(ctest_t *test) {
    outsidemark_result result;
    char line[OUTSIDEMARK_MAX_LINE_BYTES + 2];
    const char *base = "outside1 factory open 0 0 0 0 none";
    outsidemark_setup(&test_sets);
    memset(line, ' ', sizeof line);
    memcpy(line, base, strlen(base));
    CHECK_EQ_I64(test, outsidemark_read(&test_sets, line, OUTSIDEMARK_MAX_LINE_BYTES, &result), OUTSIDEMARK_BAD_FIELDS);
    CHECK_EQ_I64(test, outsidemark_read(&test_sets, line, OUTSIDEMARK_MAX_LINE_BYTES + 1u, &result), OUTSIDEMARK_TOO_LONG);
}

static void t_thirty_two_sets_limit(ctest_t *test) {
    char name[16];
    outsidemark_sets_init(&test_sets);
    for (uint32_t index = 0; index < OUTSIDEMARK_MAX_SETS; index++) {
        (void)snprintf(name, sizeof name, "set-%u", index);
        CHECK(test, outsidemark_sets_add(&test_sets, name));
    }
    CHECK_EQ_U64(test, test_sets.count, OUTSIDEMARK_MAX_SETS);
    CHECK(test, !outsidemark_sets_add(&test_sets, "set-extra"));
}

static void t_null_arguments_are_refused(ctest_t *test) {
    outsidemark_result result;
    outsidemark_setup(&test_sets);
    CHECK_EQ_I64(test, outsidemark_read(&test_sets, "x", 1, NULL), OUTSIDEMARK_ARG);
    CHECK_EQ_I64(test, outsidemark_read(NULL, "x", 1, &result), OUTSIDEMARK_ARG);
    CHECK_EQ_I64(test, outsidemark_read(&test_sets, NULL, 1, &result), OUTSIDEMARK_ARG);
    CHECK_EQ_STR(test, outsidemark_rc_name(OUTSIDEMARK_UNKNOWN_SET), "unknown set");
}

CTEST_SUITE("outsidemark",
            {"valid_ok_failed_and_open_lines", t_valid_ok_failed_and_open_lines},
            {"the_example_of_the_readme_reads_as_it_says", t_the_example_of_the_readme_reads_as_it_says},
            {"an_unknown_set_is_refused_by_name", t_an_unknown_set_is_refused_by_name},
            {"set_name_rules_and_limits", t_set_name_rules_and_limits},
            {"bad_magic_fields_outcome_and_equal", t_bad_magic_fields_outcome_and_equal},
            {"more_than_eight_fields_are_refused", t_more_than_eight_fields_are_refused},
            {"numbers_at_limit_and_overflow", t_numbers_at_limit_and_overflow},
            {"unsound_combinations_are_refused", t_unsound_combinations_are_refused},
            {"line_length_at_limit_and_above", t_line_length_at_limit_and_above},
            {"thirty_two_sets_limit", t_thirty_two_sets_limit},
            {"null_arguments_are_refused", t_null_arguments_are_refused})
