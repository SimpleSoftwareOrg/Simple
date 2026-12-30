#ifndef SYSTEMS_POSTING_EDITORIAL_POST_STEP_TESTS_POST_STEP_RULES_H
#define SYSTEMS_POSTING_EDITORIAL_POST_STEP_TESTS_POST_STEP_RULES_H

#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/post_step/post_step.h"

typedef struct post_step_rule {
    const char *name;
    uint32_t kinds;
    uint8_t when[POST_STEP_FACTS];
} post_step_rule;

__attribute__((warn_unused_result)) const post_step_rule *post_step_never(size_t *count);
__attribute__((warn_unused_result)) const post_step_rule *post_step_promises(size_t *count);

#endif
