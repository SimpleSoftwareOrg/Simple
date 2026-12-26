#include "lib/ds/relline/tests/relline_kit.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/relline/relline.h"

enum { STORY_CUTS = 6 };

typedef struct story_cut {
    uint32_t from;
    uint32_t version;
    uint32_t repair;
} story_cut;

static const story_cut g_story[STORY_CUTS] = {{0, 4, 0}, {1, 8, 0}, {1, 0, 110}, {3, 6, 0}, {4, 12, 0}, {3, 0, 112}};

void relline_kit_rows(relline_landed *rows) {
    for (uint32_t version = 1; version <= RELLINE_KIT_ROWS; version++) {
        rows[version - 1] = (relline_landed){.change = {.approval = 1100 + version, .number = 100 + version, .version = version}, .apps = 1};
    }
    rows[2].apps = 2;
    rows[4].apps = 3;
}

relline_order relline_kit_order(const relline_landed *rows, uint32_t from, uint32_t version, uint32_t repair) {
    return (relline_order){
        .landed = rows,
        .program = {.bytes = {1}},
        .landed_count = RELLINE_KIT_ROWS,
        .from = from,
        .version = version,
        .repair = repair,
    };
}

bool relline_kit_same(const relline_change *rows, uint32_t count, const uint32_t *numbers) {
    for (uint32_t index = 0; index < count; index++) {
        if (numbers[index] == 0 || rows[index].number != numbers[index]) return false;
    }
    return numbers[count] == 0;
}

bool relline_kit_story(relline *line, const relline_landed *rows) {
    bool done = relline_begin(line, 0);
    for (uint32_t index = 0; index < STORY_CUTS; index++) {
        relline_order order = relline_kit_order(rows, g_story[index].from, g_story[index].version, g_story[index].repair);
        done = done && relline_cut(line, &order).rc == RELLINE_DONE;
    }
    return done;
}
