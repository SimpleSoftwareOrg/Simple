#include <stdio.h>

#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"

enum { RULES_DOCUMENT_BYTES = 1024 };

typedef struct rules_case {
    const char *written;
    const char *said;
} rules_case;

static const char rules_data[] =
    "{\"income\":60000,\"nothing\":null,\"large\":4611686018427387903,\"empty\":[],\"costs\":["
    "{\"state\":\"paid\",\"cents\":12050,\"open\":false,\"day\":\"2026-12-24\"},{\"state\":\"open\",\"cents\":8000,\"open\":true,\"day\":\"2026-11-30\"},"
    "{\"state\":\"paid\",\"cents\":5,\"open\":true,\"day\":\"2026-12-01\"}],"
    "\"gaps\":[{\"cents\":7,\"known\":true},{\"cents\":null,\"known\":false},{\"cents\":3,\"known\":true}],"
    "\"unsure\":[{\"cents\":7,\"known\":true},{\"cents\":3,\"known\":null}]}";

static void rules_check(ctest_t *test, const rules_case *cases, size_t count) {
    static char document[RULES_DOCUMENT_BYTES];
    for (size_t index = 0; index < count; index++) {
        int bytes = snprintf(document, sizeof document,
                             "{\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":"
                             "\"${juiKnown(value: juiNumber(value: %s), otherwise: 'not known')}\"}}}]}",
                             cases[index].written);
        CHECK(test, bytes > 0 && (size_t)bytes < sizeof document);
        CHECK_EQ_STR(test, say_kit_said(document, rules_data), cases[index].said);
    }
}

static void t_whole_numbers_are_exact(ctest_t *test) {
    static const rules_case cases[] = {
        {"juiAdd(a: /income, b: 5)", "60,005"},
        {"juiAdd(a: -5, b: -7)", "\xE2\x88\x92" "12"},
        {"juiAdd(b: 1, a: juiMultiply(b: /income, a: 2))", "120,001"},
        {"juiAdd(a: /large, b: 0)", "4,611,686,018,427,387,903"},
        {"juiSubtract(a: 5, b: /income)", "\xE2\x88\x92" "59,995"},
        {"juiSubtract(a: -5, b: -7)", "2"},
        {"juiMultiply(a: -12, b: 3)", "\xE2\x88\x92" "36"},
    };
    rules_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_division_rounds_a_half_away_from_nought(ctest_t *test) {
    static const rules_case cases[] = {
        {"juiDivide(a: 5, b: 2)", "3"},
        {"juiDivide(a: -5, b: 2)", "\xE2\x88\x92" "3"},
        {"juiDivide(a: 5, b: -2)", "\xE2\x88\x92" "3"},
        {"juiDivide(a: 7, b: 3)", "2"},
        {"juiDivide(a: 30, b: 4, decimals: 2)", "7.5"},
        {"juiDivide(a: 1, b: 16, decimals: 3)", "0.063"},
        {"juiDivide(a: 8, b: 4, decimals: 2)", "2"},
        {"juiDivide(a: 1, b: 0)", "not known"},
        {"juiDivide(a: 1, b: 2, decimals: 7)", "not known"},
    };
    rules_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_list_is_counted_and_summed(ctest_t *test) {
    static const rules_case cases[] = {
        {"juiSum(values: /costs, field: 'cents')", "20,055"},
        {"juiSum(values: /costs, field: 'cents', where: 'state', is: 'paid')", "12,055"},
        {"juiSum(values: /costs, field: 'cents', where: 'open')", "8,005"},
        {"juiSum(values: /costs, field: 'cents', where: 'open', is: false)", "12,050"},
        {"juiSum(values: /costs, field: 'cents', where: 'state', is: 'lost')", "0"},
        {"juiSum(values: /empty, field: 'cents')", "0"},
        {"juiSum(values: /gaps, field: 'cents', where: 'known')", "10"},
        {"juiCount(values: /costs)", "3"},
        {"juiCount(values: /costs, where: 'open')", "2"},
        {"juiCount(values: /costs, where: 'state', is: 'paid')", "2"},
        {"juiCount(values: /gaps, where: 'known', is: false)", "1"},
        {"juiCount(values: /empty)", "0"},
        {"juiLargest(values: /costs, field: 'cents')", "12,050"},
        {"juiLargest(values: /costs, field: 'cents', where: 'open')", "8,000"},
    };
    rules_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_is_not_known_stays_not_known(ctest_t *test) {
    static const rules_case cases[] = {
        {"juiAdd(a: /nothing, b: 1)", "not known"},
        {"juiAdd(a: 1, b: /nothing)", "not known"},
        {"juiAdd(a: 1)", "not known"},
        {"juiAdd(a: /large, b: 1)", "not known"},
        {"juiSubtract(a: -2, b: /large)", "not known"},
        {"juiMultiply(a: /large, b: 3)", "not known"},
        {"juiAdd(a: juiDivide(a: 1, b: 0), b: 1)", "not known"},
        {"juiSum(values: /nothing, field: 'cents')", "not known"},
        {"juiSum(values: /gaps, field: 'cents')", "not known"},
        {"juiSum(values: /gaps, field: 'cents', where: 'known', is: false)", "not known"},
        {"juiSum(values: /unsure, field: 'cents', where: 'known')", "not known"},
        {"juiSum(values: /costs, field: 'cents', where: /nothing)", "not known"},
        {"juiCount(values: /nothing)", "not known"},
        {"juiCount(values: /unsure, where: 'known')", "not known"},
        {"juiCount(values: /costs, where: 'state', is: /nothing)", "not known"},
        {"juiLargest(values: /empty, field: 'cents')", "not known"},
        {"juiLargest(values: /gaps, field: 'cents')", "not known"},
    };
    rules_check(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_sum_of_words_is_a_fault_of_the_document(ctest_t *test) {
    static const rules_case cases[] = {
        {"juiSum(values: /costs, field: 'state')", "a sum of something that is no whole number"},
        {"juiSum(values: /costs, field: 'gone')", "a fact that is not in the data"},
        {"juiAdd(a: 'five', b: 1)", "a sum of something that is no whole number"},
    };
    rules_check(test, cases, sizeof cases / sizeof cases[0]);
}

CTEST_SUITE("say_rules",
            {"whole_numbers_are_exact", t_whole_numbers_are_exact},
            {"a_division_rounds_a_half_away_from_nought", t_a_division_rounds_a_half_away_from_nought},
            {"a_list_is_counted_and_summed", t_a_list_is_counted_and_summed},
            {"what_is_not_known_stays_not_known", t_what_is_not_known_stays_not_known},
            {"a_sum_of_words_is_a_fault_of_the_document", t_a_sum_of_words_is_a_fault_of_the_document})
