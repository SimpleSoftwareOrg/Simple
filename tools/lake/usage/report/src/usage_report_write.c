#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/report/src/usage_report_write.h"

enum { USAGE_REPORT_MILLIONTHS = 1000000 };

_Static_assert(sizeof "agent_type\t" - 1 + USAGE_TEXT_BYTES + 10 * (sizeof "\t18446744073709551615" - 1) + 1 == USAGE_GROUP_LINE_BYTES,
               "a line of the longest key and the largest numbers fits");

static const char *const usage_dimension_words[USAGE_DIMENSIONS] = {"day",     "model", "account",
                                                                    "session", "agent", "agent_type"};

static void put_number(core_buf_t *table, bool known, uint64_t number) {
    core_buf_put_char(table, '\t');
    if (known) core_buf_put_u64(table, number);
}

static bool has_price(const usage_group *group) {
    uint64_t unpriced = group->unpriced_tokens;
    uint32_t kind;
    if (unpriced == 0) return true;
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        if (group->tokens[kind] > unpriced) return true;
        unpriced -= group->tokens[kind];
    }
    return false;
}

static void put_group(core_buf_t *table, const usage_group *group) {
    uint32_t kind;
    core_buf_put_str(table, core_str_from_cstr(usage_dimension_words[group->dimension]));
    core_buf_put_char(table, '\t');
    core_buf_put_str(table, core_str_from_cstr(group->key));
    put_number(table, true, group->answers);
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        put_number(table, (group->known & (1u << kind)) != 0, group->tokens[kind]);
    }
    put_number(table, has_price(group), group->millionths / USAGE_REPORT_MILLIONTHS);
    put_number(table, true, group->unpriced_tokens);
    put_number(table, true, group->partial);
    core_buf_put_char(table, '\n');
}

bool usage_report_write(const usage_report *report, core_buf_t *table) {
    uint32_t dimension;
    uint32_t index;
    for (dimension = 0; dimension < USAGE_DIMENSIONS; dimension++) {
        for (index = 0; index < report->count; index++) {
            if (report->groups[index].dimension == dimension) put_group(table, &report->groups[index]);
        }
    }
    return !core_buf_overflow(table);
}
