#ifndef LIB_FMT_JSTR_TESTS_JSTR_JUDGE_H
#define LIB_FMT_JSTR_TESTS_JSTR_JUDGE_H

#include "lib/fmt/jstr/jstr.h"

typedef struct jstr_judge_ask {
    jstr_span_t in;
    size_t start;
    size_t max;
    char *dst;
} jstr_judge_ask;

__attribute__((warn_unused_result)) jstr_err_t jstr_judge_decode(const jstr_judge_ask *ask, jstr_result_t *res);

#endif
