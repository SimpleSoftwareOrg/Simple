#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landowed/landowed.h"

enum { RECORD = 3, FACTS = 512, KINDS = 8, CHANGES = 80, VERSIONS = 3, FOLDERS = 40, CHECKS = 13, REDS = 16, STACK = 6, HALF = 128 };

typedef struct landowed_step {
    landowed_fact fact;
    uint64_t folders[LANDOWED_FOLDERS];
    landowed_change changes[STACK];
    landowed_red reds[REDS];
} landowed_step;

static landowed g_table;
static landowed g_before;
static landowed g_again;
static landowed_step g_steps[FACTS];
static uint32_t g_accepted;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landowed_change change_of(uint32_t pick) {
    if (g_table.offer_count != 0 && pick % VERSIONS != 0) return g_table.offers[pick % g_table.offer_count].change;
    return (landowed_change){pick % CHANGES, pick % VERSIONS};
}

static landowed_red red_of(const landowed_change *change, uint32_t pick) {
    const landowed_offer *offer = &g_table.offers[pick % LANDOWED_OFFERS];
    for (uint32_t index = 0; index < g_table.offer_count; index++) {
        if (g_table.offers[index].change.change == change->change) offer = &g_table.offers[index];
    }
    if (g_table.row_count != 0 && pick % VERSIONS == 0) {
        const landowed_row *row = &g_table.rows[pick % g_table.row_count];
        return (landowed_red){row->folder, row->check};
    }
    return (landowed_red){offer->folder_count == 0 ? pick % FOLDERS : offer->folders[pick % offer->folder_count], pick % CHECKS};
}

static void fill(landowed_step *step, const uint8_t *data) {
    uint32_t pick = data[1] + (uint32_t)data[2] * CHECKS;
    landowed_fact *fact = &step->fact;
    memset(step, 0, sizeof *step);
    fact->kind = (landowed_kind)(data[0] % KINDS);
    fact->change = change_of(pick);
    if (fact->kind == LANDOWED_BREAKS_NAMED) fact->change = (landowed_change){data[1] % CHANGES, data[2] % VERSIONS};
    fact->folder_count = data[2] % (LANDOWED_FOLDERS + 2u);
    fact->landing = g_table.newest_landing + (data[0] < HALF && fact->kind == LANDOWED_LANDED ? 1u : 0u);
    fact->time_s = pick;
    fact->task = data[2];
    fact->build = (landowed_build){.change_count = data[1] % (STACK + 1u), .red_count = data[2] % (REDS + 1u)};
    for (uint32_t index = 0; index < LANDOWED_FOLDERS; index++) step->folders[index] = (pick + index * VERSIONS) % FOLDERS;
    for (uint32_t index = 0; index < STACK; index++) step->changes[index] = change_of(pick + index);
    for (uint32_t index = 0; index < REDS; index++) step->reds[index] = red_of(&step->changes[index % STACK], pick + index * index);
    fact->red = step->reds[0];
}

static landowed_rc apply(landowed *table, const landowed_step *step) {
    landowed_fact fact = step->fact;
    fact.folders = step->folders;
    fact.build.changes = step->changes;
    fact.build.reds = step->reds;
    return landowed_apply(table, &fact);
}

static bool owed(const landowed *table, const landowed_red *red) {
    for (uint32_t index = 0; index < table->row_count; index++) {
        if (table->rows[index].check == red->check && table->rows[index].folder == red->folder) return true;
    }
    return false;
}

static bool offer_covers(const landowed_offer *offer, const landowed_change *change, uint64_t folder) {
    if (offer->agreed == 0 || offer->change.change != change->change || offer->change.version != change->version) return false;
    for (uint32_t index = 0; index < offer->folder_count; index++) {
        if (offer->folders[index] == folder) return true;
    }
    return false;
}

static bool agreed(const landowed_step *step, const landowed_red *red) {
    for (uint32_t index = 0; index < step->fact.build.change_count; index++) {
        for (uint32_t offer = 0; offer < g_before.offer_count; offer++) {
            if (offer_covers(&g_before.offers[offer], &step->changes[index], red->folder)) return true;
        }
    }
    return false;
}

static void check_landed(const landowed_step *step) {
    require(step->fact.landing > g_before.newest_landing && g_table.newest_landing == step->fact.landing);
    require(g_table.row_count >= g_before.row_count);
    for (uint32_t index = 0; index < step->fact.build.red_count; index++) {
        require(owed(&g_table, &step->reds[index]));
        require(owed(&g_before, &step->reds[index]) || agreed(step, &step->reds[index]));
    }
}

static void check_table(void) {
    require(g_table.offer_count <= LANDOWED_OFFERS && g_table.row_count <= LANDOWED_ROWS);
    for (uint32_t index = 0; index < g_table.row_count; index++) {
        const landowed_row *row = &g_table.rows[index];
        require(row->landing != 0 && row->landing <= row->red_landing && row->red_landing <= g_table.newest_landing);
        require(landowed_holds_good(&g_table, row->landing));
        for (uint32_t other = 0; other < index; other++) require(g_table.rows[other].check != row->check || g_table.rows[other].folder != row->folder);
    }
    for (uint32_t index = 0; index < g_table.offer_count; index++) {
        require(g_table.offers[index].folder_count - 1u < LANDOWED_FOLDERS);
        for (uint32_t other = 0; other < index; other++) require(g_table.offers[other].change.change != g_table.offers[index].change.change);
    }
}

static void check_rows_stay(const landowed_step *step) {
    for (uint32_t index = 0; index < g_before.row_count; index++) {
        landowed_red red = {g_before.rows[index].folder, g_before.rows[index].check};
        bool paid = step->fact.kind == LANDOWED_CHECK_GREEN && red.folder == step->fact.red.folder && red.check == step->fact.red.check;
        require(owed(&g_table, &red) != paid);
    }
}

static void enter(const landowed_step *step) {
    memcpy(&g_before, &g_table, sizeof g_before);
    if (apply(&g_table, step) != LANDOWED_APPLIED) {
        require(memcmp(&g_table, &g_before, sizeof g_table) == 0);
        return;
    }
    g_accepted++;
    check_table();
    check_rows_stay(step);
    if (step->fact.kind == LANDOWED_LANDED) check_landed(step);
}

static void check_refold(void) {
    memset(&g_again, 0, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(apply(&g_again, &g_steps[index]) == LANDOWED_APPLIED);
    require(memcmp(&g_again, &g_table, sizeof g_table) == 0);
}

static void begin_landing(uint32_t landing) {
    landowed_step *step = &g_steps[g_accepted];
    memset(step, 0, sizeof *step);
    step->fact = (landowed_fact){.kind = LANDOWED_BREAKS_NAMED, .change = {CHANGES, 1}, .folder_count = 1, .landing = landing};
    step->fact.build = (landowed_build){.change_count = 1, .red_count = REDS};
    step->changes[0] = step->fact.change;
    step->folders[0] = FOLDERS + landing;
    for (uint32_t index = 0; index < REDS; index++) step->reds[index] = (landowed_red){step->folders[0], index};
    g_steps[g_accepted + 1u] = *step;
    g_steps[g_accepted + 2u] = *step;
    g_steps[g_accepted + 1u].fact.kind = LANDOWED_BREAKS_AGREED;
    g_steps[g_accepted + 2u].fact.kind = LANDOWED_LANDED;
}

static void begin(uint8_t start) {
    memset(&g_table, 0, sizeof g_table);
    g_accepted = 0;
    for (uint32_t landing = 1; landing <= start % (LANDOWED_ROWS / REDS + 1u); landing++) {
        begin_landing(landing);
        for (uint32_t index = 0; index < RECORD; index++) enter(&g_steps[g_accepted]);
        require(g_table.row_count == landing * REDS && g_table.newest_landing == landing);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    begin(size == 0 ? 0 : data[0]);
    for (size_t at = 1; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        fill(&g_steps[g_accepted], &data[at]);
        enter(&g_steps[g_accepted]);
    }
    check_refold();
    return 0;
}
