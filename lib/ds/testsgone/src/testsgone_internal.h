#ifndef LIB_DS_TESTSGONE_SRC_TESTSGONE_INTERNAL_H
#define LIB_DS_TESTSGONE_SRC_TESTSGONE_INTERNAL_H

#include "lib/ds/testsgone/testsgone.h"

int32_t testsgone_order(const testsgone_test *left, const testsgone_test *right);
bool testsgone_holds(const testsgone_list *list, const testsgone_test *test);
bool testsgone_in_folder(core_str_t target, core_str_t folder);
bool testsgone_has_folder(const testsgone_list *list, core_str_t folder);
testsgone_reason testsgone_judge(const testsgone_change *change, const testsgone_word *word);

#endif
