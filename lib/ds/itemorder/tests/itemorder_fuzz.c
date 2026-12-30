#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/itemorder/itemorder.h"

enum { ROWS = 12, BYTES = 6, FIGURES = 7, LEVELS = 5, USUAL = 3, TREES = 3 };

typedef struct fuzz_rows {
    itemorder_row rows[ROWS];
    bool taken[ROWS];
} fuzz_rows;

static fuzz_rows g_forward;
static fuzz_rows g_backward;
static uint32_t g_count;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t two_bits(uint8_t byte, uint32_t place) {
    return ((uint32_t)byte >> (2u * place)) & 3u;
}

static bool has_bit(uint8_t byte, uint32_t place) {
    return (((uint32_t)byte >> place) & 1u) != 0;
}

static itemorder_row row_of(const uint8_t *bytes, uint64_t number) {
    return (itemorder_row){
        .number = number,
        .person_level = (itemorder_level)(bytes[0] % (LEVELS + 1)),
        .agent_level = (itemorder_level)(bytes[1] % (LEVELS + 1)),
        .tree = bytes[2] % TREES,
        .age_ms = two_bits(bytes[3], 0),
        .place = two_bits(bytes[3], 1),
        .frees = two_bits(bytes[3], 2),
        .open_children = two_bits(bytes[3], 3),
        .stage = (itemorder_stage)two_bits(bytes[4], 0),
        .risk = (itemorder_risk)two_bits(bytes[4], 1),
        .waits_for_person = has_bit(bytes[5], 0),
        .waits_for_item = has_bit(bytes[5], 1),
        .folders_held = has_bit(bytes[5], 2),
        .last_level = has_bit(bytes[5], 3),
        .design_read = has_bit(bytes[5], 4),
        .early = two_bits(bytes[5], 3) == 3,
    };
}

static void read_rows(const uint8_t *data, size_t size) {
    memset(&g_forward, 0, sizeof g_forward);
    memset(&g_backward, 0, sizeof g_backward);
    g_count = 0;
    for (size_t at = 1; at + BYTES <= size && g_count < ROWS; at += BYTES) {
        g_forward.rows[g_count] = row_of(data + at, (g_count + data[0]) % ROWS + 1u);
        g_forward.taken[g_count] = has_bit(data[at + 5], 5);
        g_count++;
    }
    for (uint32_t index = 0; index < g_count; index++) {
        g_backward.rows[index] = g_forward.rows[g_count - 1 - index];
        g_backward.taken[index] = g_forward.taken[g_count - 1 - index];
    }
}

static bool plain_ready(const itemorder_row *row) {
    bool waits = row->waits_for_person || row->waits_for_item || row->folders_held;
    bool may_build = row->open_children == 0 && (row->design_read || row->early);
    return !waits && (row->stage == 0 || may_build);
}

static uint64_t plain_level(const itemorder_row *row) {
    if (row->person_level % LEVELS != 0) return row->person_level;
    return row->agent_level % LEVELS != 0 ? row->agent_level : USUAL;
}

static uint64_t plain_calm(const itemorder_row *row) {
    static const uint64_t calm[] = {1, 2, 0, 1};
    return calm[row->risk];
}

static bool plain_less(const itemorder_row *left, const itemorder_row *right, bool by_risk) {
    uint64_t one[FIGURES] = {by_risk ? plain_calm(left) : 0, plain_level(left), left->place == 0, left->place,
                             UINT32_MAX - left->frees, UINT64_MAX - left->age_ms, left->number};
    uint64_t two[FIGURES] = {by_risk ? plain_calm(right) : 0, plain_level(right), right->place == 0, right->place,
                             UINT32_MAX - right->frees, UINT64_MAX - right->age_ms, right->number};
    for (uint32_t index = 0; index < FIGURES; index++) {
        if (one[index] != two[index]) return one[index] < two[index];
    }
    return false;
}

static uint64_t plain_next(void) {
    const itemorder_row *best = NULL;
    for (uint32_t index = 0; index < g_count; index++) {
        const itemorder_row *row = &g_forward.rows[index];
        bool fits = plain_ready(row) && !g_forward.taken[index];
        if (fits && (best == NULL || plain_less(row, best, false))) best = row;
    }
    return best == NULL ? 0 : best->number;
}

static uint64_t plain_marked(uint64_t tree) {
    for (uint32_t index = 0; index < g_count; index++) {
        const itemorder_row *row = &g_forward.rows[index];
        if (row->tree == tree && row->number != tree && row->early) return row->number;
    }
    return 0;
}

static uint64_t plain_riskiest(uint64_t tree) {
    const itemorder_row *best = NULL;
    for (uint32_t index = 0; index < g_count; index++) {
        const itemorder_row *row = &g_forward.rows[index];
        bool fits = row->tree == tree && row->number != tree && row->last_level;
        if (fits && (best == NULL || plain_less(row, best, true))) best = row;
    }
    return best == NULL ? 0 : best->number;
}

static uint64_t number_of(const itemorder_row *row) {
    return row == NULL ? 0 : row->number;
}

static void check_early(uint64_t tree) {
    uint64_t marked = plain_marked(tree);
    uint64_t expected = marked != 0 ? marked : plain_riskiest(tree);
    require(number_of(itemorder_early(g_forward.rows, g_count, tree)) == expected);
    if (marked == 0) require(number_of(itemorder_early(g_backward.rows, g_count, tree)) == expected);
}

static void check_pairs(void) {
    for (uint32_t left = 0; left < g_count; left++) {
        for (uint32_t right = 0; right < g_count; right++) {
            const itemorder_row *one = &g_forward.rows[left];
            const itemorder_row *two = &g_forward.rows[right];
            require(itemorder_before(one, two) == plain_less(one, two, false));
            require(left == right || itemorder_before(one, two) != itemorder_before(two, one));
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t expected;
    read_rows(data, size);
    expected = plain_next();
    require(number_of(itemorder_next(g_forward.rows, g_count, g_forward.taken)) == expected);
    require(number_of(itemorder_next(g_backward.rows, g_count, g_backward.taken)) == expected);
    for (uint64_t tree = 0; tree < TREES; tree++) check_early(tree);
    for (uint32_t index = 0; index < g_count; index++) {
        const itemorder_row *row = &g_forward.rows[index];
        require((itemorder_ready(row) == ITEMORDER_READY) == plain_ready(row));
    }
    check_pairs();
    return 0;
}
