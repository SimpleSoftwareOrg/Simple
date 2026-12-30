#ifndef LIB_DS_TESTSGONE_SRC_TESTSGONE_INTERNAL_H
#define LIB_DS_TESTSGONE_SRC_TESTSGONE_INTERNAL_H

#include "lib/ds/testsgone/testsgone.h"

__attribute__((warn_unused_result)) int32_t testsgone_order(const testsgone_test *left, const testsgone_test *right);
__attribute__((warn_unused_result)) bool testsgone_holds(const testsgone_list *list, const testsgone_test *test);
__attribute__((warn_unused_result)) bool testsgone_in_folder(core_str_t target, core_str_t folder);
__attribute__((warn_unused_result)) bool testsgone_has_folder(const testsgone_list *list, core_str_t folder);
__attribute__((warn_unused_result)) testsgone_reason testsgone_judge(const testsgone_change *change, const testsgone_word *word);

#endif
