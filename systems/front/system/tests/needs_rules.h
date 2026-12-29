#ifndef SYSTEMS_FRONT_SYSTEM_TESTS_NEEDS_RULES_H
#define SYSTEMS_FRONT_SYSTEM_TESTS_NEEDS_RULES_H

#include <stdint.h>

#include "lib/view/declare/declare.h"
#include "systems/front/system/front_needs.h"

enum { NEEDS_RULES_WHY_BYTES = 80 };

typedef struct needs_rules_tables {
    const may_needs *needs;
    const front_whys *whys;
    const declare_action *actions;
    const char *const *page_reads;
    uint16_t action_count;
    uint16_t page_read_count;
} needs_rules_tables;

__attribute__((warn_unused_result)) const char *needs_rules_broken(const needs_rules_tables *tables, const char **action);
__attribute__((warn_unused_result)) const char *needs_rules_why(const front_whys *whys, const char *action);

#endif
