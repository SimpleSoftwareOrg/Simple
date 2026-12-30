#include "lib/sim/apprules/apprules.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/sim/apprules/src/apprules_internal.h"

static bool memory_share(apprules *rules, const apprules_config *config) {
    core_arena_t arena;
    if (!core_arena_init(&arena, config->memory, config->memory_bytes)) return false;
    for (uint32_t index = 0; index < config->count; index++) {
        uint32_t bytes = config->table[index].memory_bytes;
        if (bytes == 0) continue;
        rules->memory[index] = core_arena_alloc(&arena, bytes, APPRULES_ALIGN);
        if (rules->memory[index] == NULL) return false;
        memset(rules->memory[index], 0, bytes);
    }
    return true;
}

bool apprules_init(apprules *rules, const apprules_config *config) {
    if (rules == NULL) return false;
    memset(rules, 0, sizeof *rules);
    if (config == NULL || !apprules_table_fits(config) || !memory_share(rules, config)) return false;
    for (uint32_t index = 0; index < config->count; index++) {
        const apprules_rule *rule = &config->table[index];
        rules->rows[index].rule = rule;
        rules->rows[index].state = rule->check == NULL ? APPRULES_NOT_CHECKED : APPRULES_NEVER_LOOKED;
    }
    rules->count = config->count;
    rules->first = config->count;
    rules->ready = true;
    return true;
}

static void say(apprules *rules, uint32_t index, apprules_answer answer) {
    apprules_row *row = &rules->rows[index];
    if (answer == APPRULES_SAYS_NOT_MINE) return;
    row->looked++;
    if (answer == APPRULES_SAYS_HOLDS) {
        if (row->state == APPRULES_NEVER_LOOKED) row->state = APPRULES_HOLDS;
        return;
    }
    if (row->broken == 0) row->first = rules->last;
    if (rules->first == rules->count) rules->first = index;
    row->state = APPRULES_BROKEN;
    row->broken++;
}

static bool is_event(const rawfile_record *record) {
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return false;
    return record->payload != NULL || record->head.len == 0;
}

bool apprules_see(apprules *rules, const rawfile_record *record) {
    if (rules == NULL || !rules->ready || record == NULL || !is_event(record)) return false;
    rules->last = (apprules_place){.seq = record->head.seq, .system = record->system};
    for (uint32_t index = 0; index < rules->count; index++) {
        const apprules_rule *rule = rules->rows[index].rule;
        if (rule->check != NULL) say(rules, index, rule->check(rules->memory[index], record));
    }
    return true;
}

bool apprules_end(apprules *rules) {
    if (rules == NULL || !rules->ready) return false;
    rules->last.at_end = true;
    for (uint32_t index = 0; index < rules->count; index++) {
        const apprules_rule *rule = rules->rows[index].rule;
        if (rule->check_end != NULL) say(rules, index, rule->check_end(rules->memory[index]));
    }
    return true;
}

uint32_t apprules_count(const apprules *rules) {
    return rules == NULL ? 0 : rules->count;
}

const apprules_row *apprules_row_at(const apprules *rules, uint32_t index) {
    return index < apprules_count(rules) ? &rules->rows[index] : NULL;
}

const apprules_row *apprules_first(const apprules *rules) {
    return rules == NULL ? NULL : apprules_row_at(rules, rules->first);
}

uint32_t apprules_broken(const apprules *rules) {
    uint32_t broken = 0;
    for (uint32_t index = 0; index < apprules_count(rules); index++) {
        if (rules->rows[index].state == APPRULES_BROKEN) broken++;
    }
    return broken;
}

const char *apprules_word(apprules_state state) {
    switch (state) {
        case APPRULES_NEVER_LOOKED: return "never looked";
        case APPRULES_HOLDS: return "holds";
        case APPRULES_BROKEN: return "broken";
        case APPRULES_NOT_CHECKED:
        default: return "not checked";
    }
}
