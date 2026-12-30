#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/against/src/usage_against_parts.h"

enum { TOKENS_DIGITS = 14, NUMBER_DIGITS = 20 };

_Static_assert(sizeof "opencode\tsession\t" - 1 + USAGE_TEXT_BYTES + sizeof "\tcache_write" - 1 + 2 * (1 + TOKENS_DIGITS) +
                       sizeof "\t-" - 1 + NUMBER_DIGITS + sizeof "\tnot-counted\t" - 1 + NUMBER_DIGITS + 1 ==
                   USAGE_AGAINST_LINE_BYTES,
               "a line of the longest names and the largest numbers fits");
_Static_assert((0u + USAGE_OPENCODE) * (0u + USAGE_AGAINST_KINDS) * (1u + 2u * USAGE_AGAINST_WORST) == 0u + USAGE_AGAINST_LINES,
               "a week and its days and sessions for each program and kind");

static void put_word(core_buf_t *table, const char *word) {
    core_buf_put_str(table, core_str_from_cstr(word));
    core_buf_put_char(table, '\t');
}

static void put_tokens(core_buf_t *table, const usage_against_side *side, uint32_t kind) {
    if (usage_against_has(side, kind)) core_buf_put_u64(table, side->tokens[kind]);
    core_buf_put_char(table, '\t');
}

static void put_difference(core_buf_t *table, const usage_against_group *group, uint32_t kind) {
    uint64_t ours = group->ours.tokens[kind];
    uint64_t theirs = group->theirs.tokens[kind];
    uint64_t ppm = 0;
    bool both = usage_against_has(&group->ours, kind) && usage_against_has(&group->theirs, kind);
    if (both && usage_against_ppm(ours, theirs, &ppm)) {
        if (ours < theirs) core_buf_put_char(table, '-');
        core_buf_put_u64(table, ppm);
    }
    core_buf_put_char(table, '\t');
}

static void put_row(core_buf_t *table, const usage_against_group *group, uint32_t kind, usage_against_word word) {
    static const char *const programs[] = {"", "claude", "agy", "opencode"};
    static const char *const scopes[USAGE_AGAINST_SCOPES] = {"week", "day", "session"};
    static const char *const kinds[USAGE_AGAINST_KINDS] = {"fresh", "cache_read", "cache_write", "output"};
    static const char *const words[USAGE_AGAINST_WORDS] = {"fits", "differs", "no-total", "not-counted", "look"};
    put_word(table, programs[group->program]);
    put_word(table, scopes[group->scope]);
    put_word(table, group->key);
    put_word(table, kinds[kind]);
    put_tokens(table, &group->ours, kind);
    put_tokens(table, &group->theirs, kind);
    put_difference(table, group, kind);
    put_word(table, words[word]);
    core_buf_put_u64(table, group->without[kind]);
    core_buf_put_char(table, '\n');
}

static uint64_t gap_of(const usage_against_group *group, uint32_t kind) {
    uint64_t ours = group->ours.tokens[kind];
    uint64_t theirs = group->theirs.tokens[kind];
    if (!usage_against_has(&group->theirs, kind)) return ours;
    return ours > theirs ? ours - theirs : theirs - ours;
}

static bool is_worse(const usage_against_group *one, const usage_against_group *other, uint32_t kind) {
    bool one_named = usage_against_has(&one->theirs, kind);
    if (one_named != usage_against_has(&other->theirs, kind)) return one_named;
    if (gap_of(one, kind) != gap_of(other, kind)) return gap_of(one, kind) > gap_of(other, kind);
    return strcmp(one->key, other->key) < 0;
}

static uint32_t insert(const usage_against_group **worst, uint32_t count, const usage_against_group *group, uint32_t kind) {
    uint32_t place = count;
    while (place > 0 && is_worse(group, worst[place - 1], kind)) {
        if (place < USAGE_AGAINST_WORST) worst[place] = worst[place - 1];
        place--;
    }
    if (place < USAGE_AGAINST_WORST) worst[place] = group;
    return count < USAGE_AGAINST_WORST ? count + 1 : count;
}

static void put_worst(const usage_against *against, core_buf_t *table, const usage_against_place *place, uint32_t kind) {
    const usage_against_group *worst[USAGE_AGAINST_WORST] = {NULL};
    uint32_t count = 0;
    uint32_t index;
    for (index = 0; index < against->count; index++) {
        const usage_against_group *group = &against->groups[index];
        if (group->program != place->program || group->scope != place->scope || gap_of(group, kind) == 0) continue;
        count = insert(worst, count, group, kind);
    }
    for (index = 0; index < USAGE_AGAINST_WORST && worst[index] != NULL; index++) put_row(table, worst[index], kind, USAGE_AGAINST_LOOK);
}

static void put_program(usage_against *against, core_buf_t *table, uint8_t program) {
    const usage_against_group *week = usage_against_find(against, &(usage_against_place){program, USAGE_AGAINST_WEEK, against->week});
    uint32_t kind;
    if (week == NULL) return;
    for (kind = 0; kind < USAGE_AGAINST_KINDS; kind++) {
        usage_against_word word = usage_against_judge(week, kind);
        against->words[word]++;
        put_row(table, week, kind, word);
        if (word != USAGE_AGAINST_DIFFERS) continue;
        put_worst(against, table, &(usage_against_place){program, USAGE_AGAINST_DAY, NULL}, kind);
        put_worst(against, table, &(usage_against_place){program, USAGE_AGAINST_SESSION, NULL}, kind);
    }
}

bool usage_against_write(usage_against *against, core_buf_t *table) {
    uint8_t program;
    for (program = USAGE_CLAUDE; program <= USAGE_OPENCODE; program++) put_program(against, table, program);
    return !core_buf_overflow(table);
}
