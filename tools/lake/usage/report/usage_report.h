#ifndef TOOLS_LAKE_USAGE_REPORT_USAGE_REPORT_H
#define TOOLS_LAKE_USAGE_REPORT_USAGE_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/ds/slotindex/slotindex.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/usage/owner/usage_owner.h"
#include "tools/lake/usage/price/usage_price.h"
#include "tools/lake/usage/record/usage_record.h"

enum { USAGE_GROUPS = SLOTINDEX_SLOTS, USAGE_GROUP_LINE_BYTES = 286 };

typedef enum {
    USAGE_BY_DAY = 0,
    USAGE_BY_MODEL,
    USAGE_BY_ACCOUNT,
    USAGE_BY_SESSION,
    USAGE_BY_AGENT,
    USAGE_BY_AGENT_TYPE,
    USAGE_DIMENSIONS
} usage_dimension;

typedef enum {
    USAGE_REPORT_OK = 0,
    USAGE_REPORT_USAGE = 1,
    USAGE_REPORT_TABLE = 2,
    USAGE_REPORT_DAMAGED = 3,
    USAGE_REPORT_FULL = 5,
    USAGE_REPORT_OUTPUT = 6
} usage_report_rc;

typedef struct usage_group {
    char key[USAGE_TEXT_BYTES + 1];
    uint8_t dimension;
    uint8_t known;
    uint64_t answers;
    uint64_t tokens[USAGE_KINDS];
    uint64_t millionths;
    uint64_t unpriced_tokens;
    uint64_t partial;
} usage_group;

typedef struct usage_report {
    ports_kfs_t state;
    const usage_prices *prices;
    usage_owners *owners;
    slotindex *index;
    usage_group *groups;
    uint32_t capacity;
    uint32_t count;
    char *text;
    size_t text_bytes;
    usage_answer answer;
    usage_cost cost;
    char day[EUTIME_DAY_TEXT_BYTES + 1];
} usage_report;

usage_report_rc usage_report_run(usage_report *report);
bool usage_report_add(usage_report *report);

#endif
