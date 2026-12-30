#ifndef LIB_DS_WHOLEASK_TESTS_WHOLEASK_KIT_H
#define LIB_DS_WHOLEASK_TESTS_WHOLEASK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/wholeask/wholeask.h"
#include "lib/fmt/buildask/buildask.h"

enum { WHOLEASK_KIT_REAL = 869, WHOLEASK_KIT_ALL_MODES = 7, WHOLEASK_KIT_LIST_BYTES = WHOLEASK_LIST_BYTES + 128, WHOLEASK_KIT_NAMES_BYTES = 160 };

typedef struct wholeask_kit {
    wholeask_case given;
    buildask_question question;
    buildask_rules rules;
    wholeask_time times[WHOLEASK_TARGETS + 1];
    char list[WHOLEASK_KIT_LIST_BYTES];
    char names[BUILDASK_PARTS][WHOLEASK_KIT_NAMES_BYTES];
    wholeask_room room;
    wholeask_cut cut;
    buildask_answer parts[BUILDASK_PARTS];
    wholeask_answers answers;
    buildask_answer into;
    wholeask_joined joined;
    bool agreed;
} wholeask_kit;

extern const uint32_t wholeask_kit_real[WHOLEASK_KIT_REAL];

__attribute__((warn_unused_result)) wholeask_kit *wholeask_kit_case(const wholeask_time *times, uint32_t count);
__attribute__((warn_unused_result)) wholeask_kit *wholeask_kit_three(void);
__attribute__((warn_unused_result)) bool wholeask_kit_list(wholeask_kit *kit, uint32_t count, uint32_t digits);
__attribute__((warn_unused_result)) bool wholeask_kit_key(buildask_question *question);
__attribute__((warn_unused_result)) bool wholeask_kit_cut(wholeask_kit *kit, uint32_t parts);
__attribute__((warn_unused_result)) core_str_t wholeask_kit_words(const wholeask_kit *kit, uint32_t place);
__attribute__((warn_unused_result)) uint64_t wholeask_kit_next(core_str_t *words);
__attribute__((warn_unused_result)) uint64_t wholeask_kit_pairs(const wholeask_kit *kit, uint32_t place);
__attribute__((warn_unused_result)) bool wholeask_kit_holds(const wholeask_kit *kit, uint32_t place, const char *digits);
void wholeask_kit_answer(wholeask_kit *kit, uint32_t place);
__attribute__((warn_unused_result)) bool wholeask_kit_ask(wholeask_kit *kit, uint32_t place, const char *digits, uint32_t modes);
void wholeask_kit_red(buildask_answer *answer, uint64_t count, const char *name);
__attribute__((warn_unused_result)) buildask_check_row wholeask_kit_check(const char *name, buildask_said said);
__attribute__((warn_unused_result)) buildask_judged wholeask_kit_join(wholeask_kit *kit);

#endif
