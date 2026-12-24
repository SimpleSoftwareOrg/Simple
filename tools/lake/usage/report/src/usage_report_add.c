#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/report/usage_report.h"

enum { USAGE_REPORT_MS_PER_DAY = 86400000 };

static bool add(uint64_t *sum, uint64_t number) {
    if (number > UINT64_MAX - *sum) return false;
    *sum += number;
    return true;
}

static const char *day_of(usage_report *report) {
    int64_t number = report->answer.time_ms / USAGE_REPORT_MS_PER_DAY;
    memset(report->day, 0, sizeof report->day);
    if (number <= INT32_MAX) (void)eutime_day_to_text((int32_t)number, report->day, EUTIME_DAY_TEXT_BYTES);
    return report->day;
}

static const char *account_of(const usage_report *report) {
    const char *owner;
    if (report->answer.account[0] != '\0') return report->answer.account;
    owner = usage_owner_of(report->owners, report->answer.session);
    return owner == NULL ? "" : owner;
}

static const char *key_of(usage_report *report, uint8_t dimension) {
    static const char *const none[USAGE_DIMENSIONS] = {"(no day)",     "(no model)", "(no account)",
                                                       "(no session)", "(no agent)", "(no agent type)"};
    const usage_answer *answer = &report->answer;
    const char *keys[USAGE_DIMENSIONS] = {NULL, answer->model, NULL, answer->session, answer->agent, answer->agent_type};
    const char *key = keys[dimension];
    if (dimension == USAGE_BY_DAY) key = day_of(report);
    if (dimension == USAGE_BY_ACCOUNT) key = account_of(report);
    return key[0] == '\0' ? none[dimension] : key;
}

static usage_group *group_of(usage_report *report, uint8_t dimension, const char *key) {
    size_t length = strlen(key);
    uint32_t bucket = slotindex_of_bytes((const unsigned char *)key, (uint32_t)length);
    uint32_t slot = slotindex_first(report->index, bucket);
    usage_group *group;
    while (slot != SLOTINDEX_NONE) {
        group = &report->groups[slot];
        if (group->dimension == dimension && strcmp(group->key, key) == 0) return group;
        slot = slotindex_next(report->index, slot);
    }
    if (report->count >= report->capacity || report->count >= USAGE_GROUPS) return NULL;
    group = &report->groups[report->count];
    memset(group, 0, sizeof *group);
    memcpy(group->key, key, length);
    group->dimension = dimension;
    slotindex_add(report->index, bucket, report->count);
    report->count++;
    return group;
}

static bool add_to(usage_group *group, const usage_report *report) {
    uint32_t kind;
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        if (!add(&group->tokens[kind], report->answer.tokens[kind])) return false;
    }
    group->known = (uint8_t)(group->known | report->answer.known);
    group->answers++;
    group->partial += report->cost.partial ? 1u : 0u;
    return add(&group->millionths, report->cost.millionths) && add(&group->unpriced_tokens, report->cost.unpriced_tokens);
}

bool usage_report_add(usage_report *report) {
    uint8_t dimension;
    if (!usage_price_of(report->prices, &report->answer, &report->cost)) return false;
    for (dimension = 0; dimension < USAGE_DIMENSIONS; dimension++) {
        usage_group *group = group_of(report, dimension, key_of(report, dimension));
        if (group == NULL || !add_to(group, report)) return false;
    }
    return true;
}
