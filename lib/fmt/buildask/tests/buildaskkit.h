#ifndef LIB_FMT_BUILDASK_TESTS_BUILDASKKIT_H
#define LIB_FMT_BUILDASK_TESTS_BUILDASKKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buildask/buildask.h"

enum { BUILDASKKIT_BYTES = 65536, BUILDASKKIT_QUICK = 40, BUILDASKKIT_FOREIGN = 41, BUILDASKKIT_MACHINE = 5, BUILDASKKIT_PAIRS = 6 };

#define BUILDASKKIT_REQUIRED "//lib/a:a_test //lib/b:b_test //lib/c:c_test"

typedef struct buildaskkit_text {
    core_buf_t into;
    char bytes[BUILDASKKIT_BYTES];
} buildaskkit_text;

extern const buildask_rules buildaskkit_rules;

__attribute__((warn_unused_result)) buildask_digest buildaskkit_digest(uint8_t seed);
__attribute__((warn_unused_result)) buildask_digest buildaskkit_sum(const char *list);
__attribute__((warn_unused_result)) uint64_t buildaskkit_modes(uint32_t modes);
void buildaskkit_question(buildask_question *question);
void buildaskkit_look(buildask_question *question, uint32_t kind, const char *names);
void buildaskkit_order(buildask_order *order);
void buildaskkit_answer(buildask_answer *answer, const buildask_question *question);
void buildaskkit_full(buildask_answer *answer, const buildask_question *question);
__attribute__((warn_unused_result)) buildask_judged buildaskkit_judge_by_digest(const buildask_answer *answer, const buildask_question *question);
__attribute__((warn_unused_result)) core_str_t buildaskkit_write_question(buildaskkit_text *text, buildask_question *question);
__attribute__((warn_unused_result)) core_str_t buildaskkit_write_order(buildaskkit_text *text, buildask_order *order);
__attribute__((warn_unused_result)) core_str_t buildaskkit_write_answer(buildaskkit_text *text, const buildask_answer *answer);

#endif
