#include "lib/ds/testsgone/tests/testsgone_kit.h"

#include <string.h>

static testsgone_test split(core_str_t text) {
    testsgone_test test;
    core_str_split_once(text, core_str_from_cstr("#"), &test.target, &test.name);
    return test;
}

testsgone_test testsgone_kit_test(const char *text) {
    return split(core_str_from_cstr(text));
}

uint32_t testsgone_kit_fill(testsgone_test *into, const char *texts) {
    core_str_t rest = core_str_from_cstr(texts);
    uint32_t count = 0;
    while (rest.len > 0) {
        core_str_t text;
        core_str_split_once(rest, core_str_from_cstr(" "), &text, &rest);
        into[count] = split(text);
        count++;
    }
    return count;
}

void testsgone_kit_begin(testsgone_kit *kit, const char *before, const char *after) {
    memset(kit, 0, sizeof *kit);
    kit->change.before = (testsgone_list){kit->before, testsgone_kit_fill(kit->before, before)};
    kit->change.after = (testsgone_list){kit->after, testsgone_kit_fill(kit->after, after)};
    kit->change.words = kit->words;
    kit->change.writer_model = 1;
}

testsgone_word *testsgone_kit_say(testsgone_kit *kit, const char *test, testsgone_kind kind) {
    testsgone_word *word = &kit->words[kit->change.word_count];
    *word = (testsgone_word){.test = testsgone_kit_test(test), .kind = kind, .reader_model = 2, .reader_agrees = true};
    kit->change.word_count++;
    return word;
}

testsgone_report testsgone_kit_look(testsgone_kit *kit) {
    return testsgone_look(&kit->change, kit->findings, TESTSGONE_KIT_ROOM);
}
