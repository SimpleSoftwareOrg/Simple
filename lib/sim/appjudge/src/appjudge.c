#include "lib/sim/appjudge/appjudge.h"

#include <string.h>

#include "lib/sim/appjudge/src/appjudge_internal.h"

typedef struct rule_default {
    const char *name;
    uint32_t limit;
    uint32_t reserved;
} rule_default;

static const rule_default RULES[APPJUDGE_RULES] = {
    [APPJUDGE_NEVER_QUIET] = {.name = "never_quiet", .limit = 600},
    [APPJUDGE_TOO_MANY_EVENTS] = {.name = "too_many_events", .limit = 2000},
    [APPJUDGE_BUSY_AT_REST] = {.name = "busy_at_rest", .limit = 200},
    [APPJUDGE_GROWS] = {.name = "grows", .limit = 20},
    [APPJUDGE_OTHER_REPLAY] = {.name = "other_replay"},
    [APPJUDGE_OTHER_AFTER_RESTART] = {.name = "other_after_restart"},
    [APPJUDGE_NO_END] = {.name = "no_end", .limit = 120},
};

static bool says_something(const char *reason) {
    return core_str_trim(core_str_from_cstr(reason)).len > 0;
}

static bool limit_put(appjudge *judge, const appjudge_limit *limit) {
    appjudge_row *row;
    if (limit->rule >= APPJUDGE_RULES || limit->most == 0 || !says_something(limit->reason)) return false;
    row = &judge->rows[limit->rule];
    if (row->limit == 0 || row->reason != NULL) return false;
    row->limit = limit->most;
    row->reason = limit->reason;
    return true;
}

static bool limits_put(appjudge *judge, const appjudge_config *config) {
    if (config->limits == NULL) return config->limit_count == 0;
    for (uint32_t index = 0; index < config->limit_count; index++) {
        if (!limit_put(judge, &config->limits[index])) return false;
    }
    return true;
}

static bool unseen_put(appjudge *judge, const appjudge_config *config) {
    if (config->unseen == NULL) return config->unseen_count == 0;
    for (uint32_t index = 0; index < config->unseen_count; index++) {
        const appjudge_unseen *part = &config->unseen[index];
        if (!says_something(part->reason)) return false;
        if (!appjudge_states_hide(judge, core_str_from_cstr(part->selector))) return false;
    }
    return true;
}

bool appjudge_init(appjudge *judge, const appjudge_config *config) {
    if (judge == NULL) return false;
    memset(judge, 0, sizeof *judge);
    if (config == NULL || config->application == NULL || !appjudge_states_fit(config->application)) return false;
    for (uint32_t rule = 0; rule < APPJUDGE_RULES; rule++) {
        judge->rows[rule].name = RULES[rule].name;
        judge->rows[rule].limit = RULES[rule].limit;
    }
    judge->application = config->application;
    if (!limits_put(judge, config) || !unseen_put(judge, config)) {
        judge->application = NULL;
        return false;
    }
    judge->offset = RAWFILE_HEADER_BYTES;
    return true;
}

void appjudge_say(appjudge *judge, appjudge_rule rule, const appjudge_place *place, bool broken) {
    appjudge_row *row = &judge->rows[rule];
    row->looked++;
    if (place->value > row->most) row->most = place->value;
    if (row->state == APPJUDGE_NEVER_LOOKED) row->state = APPJUDGE_HOLDS;
    if (!broken) return;
    if (row->broken == 0) {
        row->first = *place;
        row->first.step = judge->step;
    }
    row->state = APPJUDGE_BROKEN;
    row->broken++;
}

static void reason_count(appjudge *judge, const char *why) {
    core_str_t name = core_str_from_cstr(why);
    for (uint32_t index = 0; index < APPJUDGE_REASONS; index++) {
        appjudge_reason *reason = &judge->reasons[index];
        if (reason->why == NULL) reason->why = why;
        if (!core_str_eq(core_str_from_cstr(reason->why), name)) continue;
        reason->count++;
        return;
    }
}

void appjudge_pass_over(appjudge *judge, appjudge_rule rule, const char *why) {
    judge->rows[rule].passed_over++;
    judge->rows[rule].why = why;
    if (why != NULL) reason_count(judge, why);
}

uint32_t appjudge_most(const appjudge *judge, appjudge_rule rule) {
    return judge->rows[rule].limit;
}

const appjudge_row *appjudge_row_of(const appjudge *judge, appjudge_rule rule) {
    if (judge == NULL || judge->application == NULL || rule >= APPJUDGE_RULES) return NULL;
    return &judge->rows[rule];
}

const appjudge_reason *appjudge_reason_at(const appjudge *judge, uint32_t index) {
    if (judge == NULL || index >= APPJUDGE_REASONS || judge->reasons[index].why == NULL) return NULL;
    return &judge->reasons[index];
}

uint32_t appjudge_broken(const appjudge *judge) {
    uint32_t count = 0;
    if (judge == NULL) return 0;
    for (uint32_t rule = 0; rule < APPJUDGE_RULES; rule++) {
        if (judge->rows[rule].state == APPJUDGE_BROKEN) count++;
    }
    return count;
}
