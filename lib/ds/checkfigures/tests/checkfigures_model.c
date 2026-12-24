#include "lib/ds/checkfigures/tests/checkfigures_model.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/checkfigures/checkfigures.h"

enum { FIGURES = 9, KINDS = 16, MISS = 14, BACK = 15, NEW_VERSION = 13, FALLS = 12, SAME = 11, NO_VERSION = 10, VERSIONS = 3, DAYS = 4 };

typedef struct plain_row {
    uint64_t check;
    uint32_t corner;
    uint64_t version;
    uint64_t figures[FIGURES];
    uint32_t first_day;
    uint32_t misses;
    uint32_t back_runs;
} plain_row;

checkfigures_model_sums checkfigures_model_total;

static checkfigures_row g_rows[CHECKFIGURES_MODEL_KEYS];
static plain_row g_plain[CHECKFIGURES_MODEL_KEYS];
static uint32_t g_plain_count;
static uint32_t g_capacity;

void checkfigures_model_begin(uint32_t capacity) {
    memset(g_rows, 0, sizeof g_rows);
    memset(g_plain, 0, sizeof g_plain);
    g_plain_count = 0;
    g_capacity = capacity;
}

static plain_row *plain_find(uint64_t check, uint32_t corner) {
    for (uint32_t index = 0; index < g_plain_count; index++) {
        if (g_plain[index].check == check && g_plain[index].corner == corner) return &g_plain[index];
    }
    return NULL;
}

static plain_row *plain_enter(uint64_t check, uint32_t corner) {
    plain_row *known = plain_find(check, corner);
    if (known != NULL || g_plain_count == g_capacity) return known;
    g_plain[g_plain_count] = (plain_row){.check = check, .corner = corner};
    g_plain_count++;
    return &g_plain[g_plain_count - 1u];
}

static void choose_version(plain_row *wish, uint32_t kind, uint8_t version) {
    if (kind == NEW_VERSION) memset(wish->figures, 0, sizeof wish->figures);
    if (kind == NEW_VERSION || wish->version == 0) wish->version = version % VERSIONS + 1u;
    if (kind == NO_VERSION) wish->version = 0;
}

static plain_row read_row(const uint8_t *record) {
    uint32_t kind = record[0] % KINDS;
    uint32_t falling = record[7] % FIGURES;
    plain_row wish = {.check = record[1] % CHECKFIGURES_MODEL_CHECKS + 1u, .corner = record[2] % CHECKFIGURES_MODEL_CORNERS};
    const plain_row *known = plain_find(wish.check, wish.corner);
    if (known != NULL) wish = *known;
    if (kind == SAME) return wish;
    choose_version(&wish, kind, record[3]);
    wish.first_day = record[4] % DAYS;
    for (uint32_t index = 0; index < FIGURES; index++) wish.figures[index] += record[5] >> index % 8u & 1u ? record[6] : 0u;
    if (kind == FALLS && wish.figures[falling] != 0) wish.figures[falling]--;
    return wish;
}

static checkfigures_totals totals_of(const plain_row *wish) {
    return (checkfigures_totals){.check = wish->check,
                                 .version = wish->version,
                                 .processor_ms = wish->figures[0],
                                 .wait_ms = wish->figures[1],
                                 .corner = wish->corner,
                                 .runs = wish->figures[2] & UINT32_MAX,
                                 .reds = wish->figures[3] & UINT32_MAX,
                                 .catches = wish->figures[4] & UINT32_MAX,
                                 .false_alarms = wish->figures[5] & UINT32_MAX,
                                 .unsteady = wish->figures[6] & UINT32_MAX,
                                 .left_out = wish->figures[7] & UINT32_MAX,
                                 .first_day = wish->first_day,
                                 .last_day = wish->figures[8] & UINT32_MAX};
}

static bool any_falls(const plain_row *known, const plain_row *wish) {
    uint32_t falling = 0;
    for (uint32_t index = 0; index < FIGURES; index++) falling += wish->figures[index] < known->figures[index] ? 1u : 0u;
    return falling != 0;
}

static checkfigures_rc plain_put(const plain_row *wish) {
    plain_row *known = wish->version == 0 ? NULL : plain_enter(wish->check, wish->corner);
    uint64_t old_version;
    if (wish->version == 0) return CHECKFIGURES_INCOMPLETE;
    if (known == NULL) return CHECKFIGURES_FULL;
    old_version = known->version;
    if (old_version == wish->version) {
        if (any_falls(known, wish)) return CHECKFIGURES_SMALLER;
        if (memcmp(known->figures, wish->figures, sizeof known->figures) == 0 && known->first_day == wish->first_day) return CHECKFIGURES_REPEATED;
    } else {
        known->back_runs = 0;
    }
    known->version = wish->version;
    known->first_day = wish->first_day;
    memcpy(known->figures, wish->figures, sizeof known->figures);
    return old_version == 0 || old_version == wish->version ? CHECKFIGURES_APPLIED : CHECKFIGURES_NEW_VERSION;
}

static checkfigures_rc plain_miss(const plain_row *wish) {
    plain_row *known = plain_enter(wish->check, wish->corner);
    if (known == NULL) return CHECKFIGURES_FULL;
    known->misses++;
    return CHECKFIGURES_APPLIED;
}

static checkfigures_rc plain_back(const plain_row *wish) {
    plain_row *known = plain_find(wish->check, wish->corner);
    if (known == NULL) return CHECKFIGURES_NO_SUCH_ROW;
    known->back_runs = known->figures[2] & UINT32_MAX;
    return CHECKFIGURES_APPLIED;
}

static bool same_results(const checkfigures_row *row, const plain_row *plain) {
    return row->runs == plain->figures[2] && row->reds == plain->figures[3] && row->catches == plain->figures[4] &&
           row->false_alarms == plain->figures[5] && row->unsteady == plain->figures[6] && row->left_out == plain->figures[7];
}

static bool same_rest(const checkfigures_row *row, const plain_row *plain) {
    return row->version == plain->version && row->processor_ms == plain->figures[0] && row->wait_ms == plain->figures[1] &&
           row->first_day == plain->first_day && row->last_day == plain->figures[8] && row->misses == plain->misses &&
           row->back_runs == plain->back_runs;
}

static bool same_key(uint64_t check, uint32_t corner) {
    const checkfigures_row *row = checkfigures_find(g_rows, g_capacity, check, corner);
    const plain_row *plain = plain_find(check, corner);
    if (row == NULL || plain == NULL) return row == NULL && plain == NULL;
    return row->check == check && row->corner == corner && same_results(row, plain) && same_rest(row, plain);
}

bool checkfigures_model_same(void) {
    uint32_t good = 0;
    for (uint32_t key = 0; key < CHECKFIGURES_MODEL_KEYS; key++) {
        good += same_key(key / CHECKFIGURES_MODEL_CORNERS + 1u, key % CHECKFIGURES_MODEL_CORNERS) ? 1u : 0u;
    }
    return good == CHECKFIGURES_MODEL_KEYS && checkfigures_count(g_rows, g_capacity) == g_plain_count;
}

static bool agreed(checkfigures_rc answer, checkfigures_rc wanted) {
    checkfigures_model_total.answers[wanted]++;
    return answer == wanted;
}

static bool put_agrees(const plain_row *wish) {
    checkfigures_totals totals = totals_of(wish);
    checkfigures_model_total.totals++;
    return agreed(checkfigures_put(g_rows, g_capacity, &totals), plain_put(wish));
}

bool checkfigures_model_step(const uint8_t *record) {
    plain_row wish = read_row(record);
    uint32_t kind = record[0] % KINDS;
    bool good;
    if (kind == MISS) good = agreed(checkfigures_miss(g_rows, g_capacity, wish.check, wish.corner), plain_miss(&wish));
    else if (kind == BACK) good = agreed(checkfigures_back(g_rows, g_capacity, wish.check, wish.corner), plain_back(&wish));
    else good = put_agrees(&wish);
    return good && same_key(wish.check, wish.corner);
}
