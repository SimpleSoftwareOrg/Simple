#include "lib/ds/testsgone/src/testsgone_internal.h"

static bool is_too_long(const testsgone_change *change) {
    return change->before.count > TESTSGONE_TESTS || change->after.count > TESTSGONE_TESTS || change->word_count > TESTSGONE_TESTS;
}

static uint32_t unsorted_test(const testsgone_list *list) {
    for (uint32_t index = 1; index < list->count; index++) {
        if (testsgone_order(&list->tests[index - 1], &list->tests[index]) >= 0) return index;
    }
    return 0;
}

static uint32_t unsorted_word(const testsgone_change *change) {
    for (uint32_t index = 1; index < change->word_count; index++) {
        if (testsgone_order(&change->words[index - 1].test, &change->words[index].test) >= 0) return index;
    }
    return 0;
}

static testsgone_report check_lists(const testsgone_change *change) {
    if (is_too_long(change)) return (testsgone_report){.rc = TESTSGONE_TOO_MANY};
    uint32_t place = unsorted_test(&change->before);
    if (place != 0) return (testsgone_report){.rc = TESTSGONE_BEFORE_NOT_SORTED, .place = place};
    place = unsorted_test(&change->after);
    if (place != 0) return (testsgone_report){.rc = TESTSGONE_AFTER_NOT_SORTED, .place = place};
    place = unsorted_word(change);
    if (place != 0) return (testsgone_report){.rc = TESTSGONE_WORDS_NOT_SORTED, .place = place};
    return (testsgone_report){.rc = TESTSGONE_LOOKED};
}

static uint32_t next_test(const testsgone_list *list, uint32_t place, const testsgone_test *test) {
    while (place < list->count && testsgone_order(&list->tests[place], test) < 0) place++;
    return place;
}

static bool is_at(const testsgone_list *list, uint32_t place, const testsgone_test *test) {
    return place < list->count && testsgone_order(&list->tests[place], test) == 0;
}

static uint32_t next_word(const testsgone_change *change, uint32_t place, const testsgone_test *test) {
    while (place < change->word_count && testsgone_order(&change->words[place].test, test) < 0) place++;
    return place;
}

static testsgone_reason reason_of(const testsgone_change *change, uint32_t place, const testsgone_test *test) {
    if (place == change->word_count || testsgone_order(&change->words[place].test, test) != 0) return TESTSGONE_NO_WORD;
    return testsgone_judge(change, &change->words[place]);
}

testsgone_report testsgone_look(const testsgone_change *change, testsgone_finding *findings, uint32_t room) {
    testsgone_report report = check_lists(change);
    uint32_t after = 0;
    uint32_t word = 0;
    if (report.rc != TESTSGONE_LOOKED) return report;
    for (uint32_t index = 0; index < change->before.count; index++) {
        const testsgone_test *test = &change->before.tests[index];
        after = next_test(&change->after, after, test);
        if (is_at(&change->after, after, test)) continue;
        word = next_word(change, word, test);
        testsgone_reason reason = reason_of(change, word, test);
        report.gone++;
        if (reason == TESTSGONE_EXPLAINED) continue;
        if (report.refused < room) findings[report.refused] = (testsgone_finding){index, reason};
        report.refused++;
    }
    return report;
}
