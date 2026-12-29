#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/testsgone/tests/testsgone_kit.h"

enum { DIGITS = 5, TAKEN_OUT = 40000, UNTOUCHED = 77 };

typedef struct order_row {
    const char *before;
    const char *after;
    testsgone_report report;
} order_row;

static testsgone_kit g_kit;
static char g_digits[TESTSGONE_TESTS * DIGITS];
static testsgone_test g_before[TESTSGONE_TESTS];
static testsgone_test g_after[TESTSGONE_TESTS];

static void check_report(ctest_t *test, testsgone_report report, testsgone_report wanted) {
    CHECK_EQ_U64(test, report.rc, wanted.rc);
    CHECK_EQ_U64(test, report.place, wanted.place);
    CHECK_EQ_U64(test, report.gone, wanted.gone);
    CHECK_EQ_U64(test, report.refused, wanted.refused);
}

static void check_finding(ctest_t *test, testsgone_finding finding, uint32_t place) {
    CHECK_EQ_U64(test, finding.test, place);
    CHECK_EQ_U64(test, finding.reason, TESTSGONE_NO_WORD);
}

static void t_a_deleted_test_without_a_word_is_named(ctest_t *test) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_NEW);
    CHECK_EQ_U64(test, g_kit.change.before.count, g_kit.change.after.count);
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_LOOKED, 0, 1, 1});
    check_finding(test, g_kit.findings[0], 1);
}

static void t_nothing_gone_needs_no_word(ctest_t *test) {
    static const testsgone_change nothing = {.writer_model = 1};
    testsgone_report good = {.rc = TESTSGONE_LOOKED};
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_OLD);
    check_report(test, testsgone_kit_look(&g_kit), good);
    testsgone_kit_begin(&g_kit, "", TESTSGONE_KIT_OLD);
    check_report(test, testsgone_kit_look(&g_kit), good);
    check_report(test, testsgone_look(&nothing, NULL, 0), good);
}

static void t_every_gone_test_is_counted_when_room_is_short(ctest_t *test) {
    testsgone_report all = {TESTSGONE_LOOKED, 0, 4, 4};
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, "");
    check_report(test, testsgone_kit_look(&g_kit), all);
    for (uint32_t index = 0; index < all.gone; index++) check_finding(test, g_kit.findings[index], index);
    memset(g_kit.findings, 0, sizeof g_kit.findings);
    g_kit.findings[1].test = UNTOUCHED;
    check_report(test, testsgone_look(&g_kit.change, g_kit.findings, 1), all);
    check_finding(test, g_kit.findings[0], 0);
    CHECK_EQ_U64(test, g_kit.findings[1].test, UNTOUCHED);
    check_report(test, testsgone_look(&g_kit.change, NULL, 0), all);
}

static void say_moved(const char *test) {
    testsgone_word *word = testsgone_kit_say(&g_kit, test, TESTSGONE_MOVED);
    word->names = (testsgone_list){g_kit.names, testsgone_kit_fill(g_kit.names, TESTSGONE_KIT_N1)};
}

static void t_a_word_for_another_test_explains_nothing(ctest_t *test) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_NEW);
    say_moved("lib/ds/alpha:order_test#secon");
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_LOOKED, 0, 1, 1});
    check_finding(test, g_kit.findings[0], 1);
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_NEW);
    say_moved(TESTSGONE_KIT_B1);
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_LOOKED, 0, 1, 1});
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_NEW);
    (void)testsgone_kit_say(&g_kit, TESTSGONE_KIT_A1, TESTSGONE_NO_KIND);
    say_moved(TESTSGONE_KIT_A2);
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_LOOKED, 0, 1, 0});
}

static void check_words_refused(ctest_t *test, const char *first, const char *second) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, "");
    say_moved(first);
    say_moved(second);
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_WORDS_NOT_SORTED, 1, 0, 0});
}

static void t_a_list_that_is_not_sorted_is_refused(ctest_t *test) {
    static const order_row rows[] = {
        {TESTSGONE_KIT_A2 " " TESTSGONE_KIT_A1 " " TESTSGONE_KIT_B1, TESTSGONE_KIT_OLD, {TESTSGONE_BEFORE_NOT_SORTED, 1, 0, 0}},
        {TESTSGONE_KIT_A1 " " TESTSGONE_KIT_A2 " " TESTSGONE_KIT_A2, TESTSGONE_KIT_OLD, {TESTSGONE_BEFORE_NOT_SORTED, 2, 0, 0}},
        {TESTSGONE_KIT_OLD, TESTSGONE_KIT_OLD " " TESTSGONE_KIT_B1, {TESTSGONE_AFTER_NOT_SORTED, 4, 0, 0}},
        {TESTSGONE_KIT_OLD, TESTSGONE_KIT_A1 " " TESTSGONE_KIT_A1, {TESTSGONE_AFTER_NOT_SORTED, 1, 0, 0}},
        {TESTSGONE_KIT_A2 " " TESTSGONE_KIT_A1, TESTSGONE_KIT_B2 " " TESTSGONE_KIT_B1, {TESTSGONE_BEFORE_NOT_SORTED, 1, 0, 0}},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        testsgone_kit_begin(&g_kit, rows[index].before, rows[index].after);
        check_report(test, testsgone_kit_look(&g_kit), rows[index].report);
    }
    check_words_refused(test, TESTSGONE_KIT_A2, TESTSGONE_KIT_A1);
    check_words_refused(test, TESTSGONE_KIT_A1, TESTSGONE_KIT_A1);
}

static void t_the_border_between_target_and_name_counts(ctest_t *test) {
    testsgone_kit_begin(&g_kit, "a#bc", "ab#c");
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_LOOKED, 0, 1, 1});
    testsgone_kit_begin(&g_kit, "lib/a:x#first lib/a:x_test#a lib/ab:x#a", "");
    check_report(test, testsgone_kit_look(&g_kit), (testsgone_report){TESTSGONE_LOOKED, 0, 3, 3});
}

static void write_digits(char *into, uint32_t number) {
    for (uint32_t digit = DIGITS; digit > 0; digit--) {
        into[digit - 1] = "0123456789"[number % 10];
        number /= 10;
    }
}

static testsgone_change fill_many(void) {
    core_str_t target = core_str_from_cstr("lib/ds/big:x_test");
    uint32_t kept = 0;
    for (uint32_t index = 0; index < TESTSGONE_TESTS; index++) {
        char *digits = &g_digits[index * DIGITS];
        write_digits(digits, index);
        g_before[index] = (testsgone_test){target, {digits, DIGITS}};
        if (index == TAKEN_OUT) continue;
        g_after[kept] = g_before[index];
        kept++;
    }
    return (testsgone_change){.before = {g_before, TESTSGONE_TESTS}, .after = {g_after, kept}, .writer_model = 1};
}

static void t_sixty_five_thousand_tests_are_read(ctest_t *test) {
    testsgone_change many = fill_many();
    testsgone_finding finding = {0, TESTSGONE_EXPLAINED};
    testsgone_report too_many = {.rc = TESTSGONE_TOO_MANY};
    check_report(test, testsgone_look(&many, &finding, 1), (testsgone_report){TESTSGONE_LOOKED, 0, 1, 1});
    check_finding(test, finding, TAKEN_OUT);
    many.before.count++;
    check_report(test, testsgone_look(&many, &finding, 1), too_many);
    many.before.count--;
    many.after.count = TESTSGONE_TESTS + 1;
    check_report(test, testsgone_look(&many, &finding, 1), too_many);
    many.after.count = 0;
    many.word_count = TESTSGONE_TESTS + 1;
    check_report(test, testsgone_look(&many, &finding, 1), too_many);
}

CTEST_SUITE("testsgone_list",
            {"a_deleted_test_without_a_word_is_named", t_a_deleted_test_without_a_word_is_named},
            {"nothing_gone_needs_no_word", t_nothing_gone_needs_no_word},
            {"every_gone_test_is_counted_when_room_is_short", t_every_gone_test_is_counted_when_room_is_short},
            {"a_word_for_another_test_explains_nothing", t_a_word_for_another_test_explains_nothing},
            {"a_list_that_is_not_sorted_is_refused", t_a_list_that_is_not_sorted_is_refused},
            {"the_border_between_target_and_name_counts", t_the_border_between_target_and_name_counts},
            {"sixty_five_thousand_tests_are_read", t_sixty_five_thousand_tests_are_read})
