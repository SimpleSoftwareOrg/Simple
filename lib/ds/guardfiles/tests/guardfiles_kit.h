#ifndef LIB_DS_GUARDFILES_TESTS_GUARDFILES_KIT_H
#define LIB_DS_GUARDFILES_TESTS_GUARDFILES_KIT_H

#include <stdint.h>

#include "lib/ds/guardfiles/guardfiles.h"

#define GUARDFILES_KIT_LIST "tools/guard/files.tsv"

enum { GUARDFILES_KIT_ANSWERS = 300 };

typedef struct guardfiles_kit_case {
    const char *way;
    const char *before;
    const char *after;
    guardfiles_answer answer;
} guardfiles_kit_case;

extern guardfiles_answer guardfiles_kit_answers[GUARDFILES_KIT_ANSWERS];

__attribute__((warn_unused_result)) guardfiles_file guardfiles_kit_file(const char *text);
__attribute__((warn_unused_result)) guardfiles_change guardfiles_kit_change(const char *path, const char *before, const char *after);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_kit_judge(const char *list, const guardfiles_change *changes, uint32_t count);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_kit_one(const char *way, guardfiles_file before, guardfiles_file after);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_kit_run(const guardfiles_kit_case *one);

#endif
