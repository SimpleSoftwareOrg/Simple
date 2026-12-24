#ifndef TOOLS_CREW_DISPATCH_DISPATCH_COUNT_H
#define TOOLS_CREW_DISPATCH_DISPATCH_COUNT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/dispatchrule/dispatchrule.h"
#include "tools/crew/dispatch/dispatch_read.h"

enum { DISPATCH_WHOLE_DAYS_LEAST = 2, DISPATCH_CASES_LEAST = 20 };

typedef enum { DISPATCH_NO_CASE = 0, DISPATCH_SAME, DISPATCH_DIFFERENT, DISPATCH_NOT_DECIDED } dispatch_result;

typedef struct dispatch_score {
    uint64_t same;
    uint64_t different;
    uint64_t not_decided;
    uint64_t cases;
} dispatch_score;

typedef struct dispatch_count {
    uint32_t days;
    uint32_t whole_days;
    uint64_t events;
    uint64_t by_rule;
    int32_t latest;
    dispatch_score rules[DISPATCHRULE_RULES_MOST];
} dispatch_count;

typedef struct dispatch_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} dispatch_out;

dispatch_result dispatch_compare(const dispatchrule_table *table, uint32_t rule, const dispatch_case *row);
bool dispatch_add(dispatch_count *count, const dispatchrule_table *table, const dispatch_day *day);
bool dispatch_ready(const dispatch_count *count, uint32_t rule);

bool dispatch_write_head(const dispatch_out *out);
bool dispatch_write_differences(const dispatchrule_table *table, const dispatch_day *day, const dispatch_out *out);
bool dispatch_write_count(const dispatchrule_table *table, const dispatch_count *count, const dispatch_out *out);

#endif
