#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/stagetable/stagetable.h"
#include "lib/ds/stagetable/tests/stagetable_kit.h"

enum {
    CHANGES_MOST = 24,
    FIELDS = 8,
    VALUES = STAGETABLE_THE_WORK + 2,
    PAPERS = STAGETABLE_REPORT + 1,
    FAR_PLACE = 40,
    KINDS = STAGETABLE_KINDS - 1
};

typedef struct fuzz_change {
    uint8_t row;
    uint8_t field;
    uint8_t place;
    uint8_t value;
} fuzz_change;

typedef struct plain_ways {
    bool from[STAGETABLE_STAGES][STAGETABLE_STAGES];
    bool ends[STAGETABLE_STAGES];
} plain_ways;

static stagetable_kit_copy g_copy;
static plain_ways g_ways;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void change_row(stagetable_row *row, const fuzz_change *change) {
    stagetable_step step = (stagetable_step)(change->value % VALUES);
    if (change->field % FIELDS == 0) row->beside[change->place % STAGETABLE_BESIDE_MOST] = step;
    if (change->field % FIELDS == 1) row->beside_without_screen[change->place % STAGETABLE_BESIDE_MOST] = step;
    if (change->field % FIELDS == 2) row->worker = (stagetable_worker)(change->value % (STAGETABLE_OTHER_SYSTEM + 1));
    if (change->field % FIELDS == 3) row->gets = (stagetable_paper)(change->value % PAPERS);
    if (change->field % FIELDS == 4) row->silence_minutes = change->value;
    if (change->field % FIELDS == 5) row->doer = change->value % 2 == 0 ? "" : "check";
    if (change->field % FIELDS >= 6) row->follow[change->place % STAGETABLE_ANSWERS] = step;
}

static void no_longer_closes(stagetable_row *row, stagetable_step step) {
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        if (row->follow[answer] == STAGETABLE_CLOSED) row->follow[answer] = step;
    }
}

static void apply(const fuzz_change *change) {
    uint32_t place = change->row % FAR_PLACE;
    stagetable_step step = (stagetable_step)(change->value % VALUES);
    if (place < g_copy.table.own.count) change_row(&g_copy.rows[place], change);
    if (place == FAR_PLACE - 1) g_copy.table.work = step;
    if (place == FAR_PLACE - 2) g_copy.table.own.count = change->value % (g_copy.table.own.count + 1);
    if (place == FAR_PLACE - 3) g_copy.rows[change->place % STAGETABLE_KIT_ROOM].stage = step;
    if (place == FAR_PLACE - 4) g_copy.rows[change->place % STAGETABLE_KIT_ROOM].undone = step;
    if (place == FAR_PLACE - 5) no_longer_closes(&g_copy.rows[change->place % STAGETABLE_KIT_ROOM], step);
}

static uint32_t times(stagetable_step stage) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < g_copy.table.own.count; index++) found += g_copy.rows[index].stage == stage ? 1u : 0u;
    return stage > STAGETABLE_NOWHERE && stage < STAGETABLE_STAGES ? found : 0;
}

static stagetable_step real(stagetable_step step) {
    return step == STAGETABLE_THE_WORK ? g_copy.table.work : step;
}

static bool leads(stagetable_step step) {
    return times(real(step)) > 0 || (real(step) >= STAGETABLE_CLOSED && real(step) <= STAGETABLE_STAYS);
}

static bool known_or_none(stagetable_step step) {
    return step == STAGETABLE_NOWHERE || times(step) > 0;
}

static bool plain_beside(const stagetable_row *row) {
    bool right = true;
    for (uint32_t index = 0; index < STAGETABLE_BESIDE_MOST; index++) {
        right = right && known_or_none(row->beside[index]) && known_or_none(row->beside_without_screen[index]);
    }
    return right;
}

static bool plain_shape(const stagetable_row *row) {
    bool right = times(row->stage) == 1 && row->worker != STAGETABLE_NO_WORKER && leads(row->undone) && plain_beside(row);
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) right = right && leads(row->follow[answer]);
    return right;
}

static void plain_direct(void) {
    memset(&g_ways, 0, sizeof g_ways);
    for (uint32_t index = 0; index < g_copy.table.own.count; index++) {
        const stagetable_row *row = &g_copy.rows[index];
        g_ways.from[row->stage][row->stage] = true;
        for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
            stagetable_step next = real(row->follow[answer]);
            if (next < STAGETABLE_STAGES) g_ways.from[row->stage][next] = true;
            if (next == STAGETABLE_CLOSED) g_ways.ends[row->stage] = true;
        }
    }
}

static void add_ways(uint32_t from, uint32_t middle) {
    if (!g_ways.from[from][middle]) return;
    for (uint32_t next = 0; next < STAGETABLE_STAGES; next++) {
        if (g_ways.from[middle][next]) g_ways.from[from][next] = true;
    }
}

static void plain_whole(void) {
    for (uint32_t middle = 0; middle < STAGETABLE_STAGES; middle++) {
        for (uint32_t from = 0; from < STAGETABLE_STAGES; from++) add_ways(from, middle);
    }
}

static bool plain_way(const stagetable_row *row) {
    bool ends = false;
    for (uint32_t next = 0; next < STAGETABLE_STAGES; next++) {
        ends = ends || (g_ways.from[row->stage][next] && g_ways.ends[next]);
    }
    return ends && g_ways.from[g_copy.rows[0].stage][row->stage];
}

static bool same_question(const stagetable_row *row, stagetable_step next) {
    const stagetable_row *row_after;
    if (next == STAGETABLE_AGAIN) return true;
    if (next >= STAGETABLE_STAGES) return false;
    row_after = stagetable_kit_find(&g_copy, next);
    return row_after->worker == STAGETABLE_PERSON && row_after->gets == row->gets;
}

static bool plain_worker(const stagetable_row *row) {
    bool right = row->worker != STAGETABLE_PROGRAM || strlen(row->doer) > 0;
    if (row->silence_minutes > 0) right = right && row->worker == STAGETABLE_PERSON && row->stage != STAGETABLE_APPROVAL;
    if (row->worker != STAGETABLE_PERSON) return right;
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        right = right && !same_question(row, real(row->follow[answer]));
    }
    return right;
}

static bool plain_sound(void) {
    bool right = g_copy.table.own.count > 0 && times(g_copy.table.work) > 0;
    for (uint32_t index = 0; index < g_copy.table.own.count; index++) right = right && plain_shape(&g_copy.rows[index]);
    if (!right) return false;
    plain_direct();
    plain_whole();
    for (uint32_t index = 0; index < g_copy.table.own.count; index++) {
        right = right && plain_way(&g_copy.rows[index]) && plain_worker(&g_copy.rows[index]);
    }
    return right;
}

static void require_reads(void) {
    for (uint32_t stage = 0; stage < VALUES; stage++) {
        for (uint32_t answer = 0; answer <= STAGETABLE_ANSWERS; answer++) {
            stagetable_step next = stagetable_next(&g_copy.table, (stagetable_step)stage, (stagetable_answer)answer);
            bool known = times((stagetable_step)stage) > 0 && answer < STAGETABLE_ANSWERS;
            require(known ? leads(next) : next == STAGETABLE_NOWHERE);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t digest[STAGETABLE_DIGEST_BYTES];
    stagetable_finding finding;
    if (size == 0) return 0;
    stagetable_kit_take(&g_copy, (stagetable_kind)(data[0] % KINDS + 1));
    for (size_t index = 0; index < CHANGES_MOST && (index + 1) * sizeof(fuzz_change) < size; index++) {
        fuzz_change change;
        memcpy(&change, data + 1 + index * sizeof change, sizeof change);
        apply(&change);
    }
    finding = stagetable_sound(&g_copy.table);
    require((finding.fault == STAGETABLE_SOUND) == plain_sound());
    require(stagetable_digest(&g_copy.table, digest));
    if (finding.fault == STAGETABLE_SOUND) require_reads();
    return 0;
}
