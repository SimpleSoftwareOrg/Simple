#ifndef LIB_DS_TESTSGONE_TESTS_TESTSGONE_KIT_H
#define LIB_DS_TESTSGONE_TESTS_TESTSGONE_KIT_H

#include "lib/ds/testsgone/testsgone.h"

enum { TESTSGONE_KIT_ROOM = 8 };

#define TESTSGONE_KIT_A1 "lib/ds/alpha:order_test#first"
#define TESTSGONE_KIT_A2 "lib/ds/alpha:order_test#second"
#define TESTSGONE_KIT_B1 "lib/ds/beta:rule_test#first"
#define TESTSGONE_KIT_B2 "lib/ds/beta:rule_test#last"
#define TESTSGONE_KIT_N1 "lib/ds/gamma:rule_test#second"
#define TESTSGONE_KIT_OLD TESTSGONE_KIT_A1 " " TESTSGONE_KIT_A2 " " TESTSGONE_KIT_B1 " " TESTSGONE_KIT_B2
#define TESTSGONE_KIT_NEW TESTSGONE_KIT_A1 " " TESTSGONE_KIT_B1 " " TESTSGONE_KIT_B2 " " TESTSGONE_KIT_N1

typedef struct testsgone_kit {
    testsgone_test before[TESTSGONE_KIT_ROOM];
    testsgone_test after[TESTSGONE_KIT_ROOM];
    testsgone_test names[TESTSGONE_NAMES + 1];
    testsgone_word words[TESTSGONE_KIT_ROOM];
    testsgone_finding findings[TESTSGONE_KIT_ROOM];
    testsgone_change change;
} testsgone_kit;

__attribute__((warn_unused_result)) testsgone_test testsgone_kit_test(const char *text);
__attribute__((warn_unused_result)) uint32_t testsgone_kit_fill(testsgone_test *into, const char *texts);
void testsgone_kit_begin(testsgone_kit *kit, const char *before, const char *after);
__attribute__((warn_unused_result)) testsgone_word *testsgone_kit_say(testsgone_kit *kit, const char *test, testsgone_kind kind);
__attribute__((warn_unused_result)) testsgone_report testsgone_kit_look(testsgone_kit *kit);

#endif
