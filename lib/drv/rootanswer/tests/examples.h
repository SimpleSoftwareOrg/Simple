#ifndef LIB_DRV_ROOTANSWER_TESTS_EXAMPLES_H
#define LIB_DRV_ROOTANSWER_TESTS_EXAMPLES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef struct example {
    core_str_t name;
    core_str_t text;
    bool good;
} example;

__attribute__((warn_unused_result)) bool example_next(uint32_t *place, const char *kind, example *found);

#endif
