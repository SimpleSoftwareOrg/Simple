#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/against/src/usage_against_parts.h"

static const int64_t ms_per_day = 86400000;

bool usage_against_start(usage_against *against) {
    against->count = 0;
    against->line = 0;
    memset(against->index, 0, sizeof *against->index);
    memset(against->words, 0, sizeof against->words);
    memset(against->week, 0, sizeof against->week);
    return eutime_day_to_text(against->first_day, against->week, EUTIME_DAY_TEXT_BYTES) == EUTIME_DAY_TEXT_BYTES;
}

static uint32_t bucket_of(const char *key) {
    uint32_t length = 0;
    while (key[length] != '\0') length++;
    return slotindex_of_bytes((const unsigned char *)key, length);
}

usage_against_group *usage_against_find(const usage_against *against, const usage_against_place *place) {
    uint32_t slot = slotindex_first(against->index, bucket_of(place->key));
    while (slot != SLOTINDEX_NONE) {
        usage_against_group *group = &against->groups[slot];
        if (group->program == place->program && group->scope == place->scope && strcmp(group->key, place->key) == 0) return group;
        slot = slotindex_next(against->index, slot);
    }
    return NULL;
}

usage_against_group *usage_against_group_of(usage_against *against, const usage_against_place *place) {
    usage_against_group *group = usage_against_find(against, place);
    if (group != NULL) return group;
    if (against->count >= against->capacity || against->count >= USAGE_AGAINST_GROUPS) return NULL;
    group = &against->groups[against->count];
    memset(group, 0, sizeof *group);
    memcpy(group->key, place->key, strlen(place->key));
    group->program = place->program;
    group->scope = place->scope;
    slotindex_add(against->index, bucket_of(place->key), against->count);
    against->count++;
    return group;
}

static bool side_of(const usage_answer *answer, usage_against_side *side) {
    static const uint8_t kinds[USAGE_KINDS] = {USAGE_AGAINST_FRESH,       USAGE_AGAINST_CACHE_READ, USAGE_AGAINST_CACHE_WRITE,
                                               USAGE_AGAINST_CACHE_WRITE, USAGE_AGAINST_OUTPUT,     USAGE_AGAINST_OUTPUT};
    uint32_t kind;
    memset(side, 0, sizeof *side);
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        bool known = (answer->known & (1u << kind)) != 0;
        if (known && !usage_against_add(side, kinds[kind], answer->tokens[kind])) return false;
    }
    return true;
}

static bool put_side(usage_against *against, const usage_against_place *place, const usage_against_side *side) {
    usage_against_group *group = usage_against_group_of(against, place);
    uint32_t kind;
    if (group == NULL) return false;
    for (kind = 0; kind < USAGE_AGAINST_KINDS; kind++) {
        if (!usage_against_has(side, kind)) {
            group->without[kind]++;
        } else if (!usage_against_add(&group->ours, kind, side->tokens[kind])) {
            return false;
        }
    }
    return true;
}

static bool is_in_week(usage_against *against) {
    int32_t place;
    for (place = 0; place < USAGE_AGAINST_DAYS; place++) {
        if (against->answer.time_ms / ms_per_day != against->first_day + place) continue;
        memset(against->day, 0, sizeof against->day);
        return eutime_day_to_text(against->first_day + place, against->day, EUTIME_DAY_TEXT_BYTES) == EUTIME_DAY_TEXT_BYTES;
    }
    return false;
}

usage_against_rc usage_against_answer(usage_against *against) {
    const usage_answer *answer = &against->answer;
    const char *session = answer->session[0] == '\0' ? "(no session)" : answer->session;
    const usage_against_place places[USAGE_AGAINST_SCOPES] = {{answer->harness, USAGE_AGAINST_WEEK, against->week},
                                                              {answer->harness, USAGE_AGAINST_DAY, against->day},
                                                              {answer->harness, USAGE_AGAINST_SESSION, session}};
    usage_against_side side;
    uint32_t scope;
    if (!is_in_week(against)) return USAGE_AGAINST_OK;
    if (!side_of(answer, &side)) return USAGE_AGAINST_FULL;
    for (scope = 0; scope < USAGE_AGAINST_SCOPES; scope++) {
        if (!put_side(against, &places[scope], &side)) return USAGE_AGAINST_FULL;
    }
    return USAGE_AGAINST_OK;
}
