#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/freshrule/freshrule.h"
#include "lib/ds/freshrule/tests/freshrule_kit.h"

enum { TARGETS = 16, PROOFS = 8, SAID = 4, SMALL = 8, MOST_RUNS = 5, PROOF_BYTES = 2 };

typedef struct fuzz_input {
    uint8_t sides[TARGETS];
    uint8_t runs[FRESHRULE_RUNS][TARGETS];
    uint8_t run_count;
    uint8_t trusted;
    uint8_t oldest;
    uint8_t not_done;
    uint8_t past_from;
    uint8_t fresh_from;
    uint8_t verdict;
    uint8_t proofs[PROOFS][PROOF_BYTES];
} fuzz_input;

typedef struct plain {
    freshrule_verdict verdict;
    uint32_t compared;
    uint32_t different;
    uint32_t unsteady;
    uint32_t without_fresh;
    uint32_t without_stored;
    bool marks[TARGETS];
} plain;

static fuzz_input g_input;
static freshrule_target g_fresh[TARGETS];
static freshrule_target g_stored[TARGETS];
static freshrule_target g_runs[FRESHRULE_RUNS][TARGETS];
static freshrule_proof g_proofs[PROOFS];
static freshrule_past g_past;
static freshrule_night g_night;
static freshrule_result g_result;
static freshrule_result g_again;
static plain g_plain;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t fresh_of(uint64_t target) {
    return g_input.sides[target] % SAID;
}

static uint32_t stored_of(uint64_t target) {
    return g_input.sides[target] / SAID % SAID;
}

static bool settled(uint32_t said) {
    return said == 1 || said == 2;
}

static void add(freshrule_list *list, freshrule_target *rows, freshrule_target row) {
    if (row.said == FRESHRULE_NO_RESULT) return;
    rows[list->count] = row;
    list->targets = rows;
    list->count++;
}

static void fill_lists(void) {
    for (uint32_t target = 0; target < TARGETS; target++) {
        add(&g_night.fresh.list, g_fresh, (freshrule_target){target, (freshrule_said)fresh_of(target)});
        add(&g_night.stored.list, g_stored, (freshrule_target){target, (freshrule_said)stored_of(target)});
        for (uint32_t run = 0; run < FRESHRULE_RUNS; run++) {
            uint32_t other = TARGETS - 1u - target;
            add(&g_night.runs[run], g_runs[run], (freshrule_target){other, (freshrule_said)(g_input.runs[run][other] % SAID)});
        }
    }
}

static void fill_rest(void) {
    g_night.stored.engine = freshrule_kit_digest(1);
    g_night.fresh.tree = freshrule_kit_digest(g_input.fresh_from % SMALL == 1 ? 1 : 0);
    g_night.fresh.engine = freshrule_kit_digest(g_input.fresh_from % SMALL == 2 ? 0 : 1);
    g_night.fresh.image = freshrule_kit_digest(g_input.fresh_from % SMALL == 3 ? 1 : 0);
    g_night.fresh_verdict = (buildask_verdict)(g_input.verdict % 5);
    g_night.oldest_answer = g_input.oldest % SMALL;
    g_night.run_count = g_input.run_count % MOST_RUNS;
    g_past.trusted = g_input.trusted % SMALL;
    g_past.nights_not_done = g_input.not_done % SAID;
    g_past.engine = freshrule_kit_digest(g_input.past_from % SAID == 1 ? 0 : 1);
    g_past.image = freshrule_kit_digest(g_input.past_from % SAID == 2 ? 1 : 0);
    for (uint32_t index = 0; index < PROOFS; index++) {
        const uint8_t *bytes = g_input.proofs[index];
        g_proofs[index] = freshrule_kit_proof(bytes[0] % SMALL, bytes[1] % SAID == 1 ? 0 : 1, bytes[1] % SAID == 2 ? 1 : 0);
    }
}

static bool plain_mark(uint32_t target) {
    for (uint32_t run = 0; run < FRESHRULE_RUNS && run < g_night.run_count; run++) {
        if (g_input.runs[run][target] % SAID == stored_of(target)) return true;
    }
    return false;
}

static void plain_sums(void) {
    for (uint32_t target = 0; target < TARGETS; target++) {
        uint32_t fresh = fresh_of(target);
        uint32_t stored = stored_of(target);
        if (fresh == 0 && stored == 0) continue;
        g_plain.without_fresh += settled(fresh) ? 0u : 1u;
        g_plain.without_stored += settled(stored) ? 0u : 1u;
        if (!settled(fresh) || !settled(stored)) continue;
        g_plain.compared++;
        if (fresh == stored) continue;
        g_plain.different++;
        g_plain.marks[target] = plain_mark(target);
        g_plain.unsteady += g_plain.marks[target] ? 1u : 0u;
    }
}

static freshrule_verdict plain_verdict(void) {
    if (g_plain.different != 0) {
        if (g_plain.unsteady == g_plain.different) return FRESHRULE_UNSTEADY;
        return g_night.run_count < 3 ? FRESHRULE_ASK_AGAIN : FRESHRULE_DIFFERS;
    }
    if (g_plain.compared == 0 || g_plain.without_fresh + g_plain.without_stored != 0) return FRESHRULE_NOT_DONE;
    return FRESHRULE_SAME;
}

static void judge_plainly(void) {
    uint32_t verdict = g_input.verdict % 5;
    uint32_t from = g_input.fresh_from % SMALL;
    memset(&g_plain, 0, sizeof g_plain);
    if (settled(verdict) && (from == 0 || from > 3)) plain_sums();
    g_plain.verdict = plain_verdict();
}

static void check_sums(const freshrule_result *result) {
    require(result->verdict == g_plain.verdict);
    require(result->compared == g_plain.compared && result->different == g_plain.different);
    require(result->unsteady == g_plain.unsteady);
    require(result->without_fresh == g_plain.without_fresh && result->without_stored == g_plain.without_stored);
}

static void check_marks(void) {
    for (uint32_t index = 0; index < g_result.different; index++) {
        const freshrule_difference *row = &g_result.differences[index];
        require(row->target < TARGETS && (index == 0 || row[-1].target < row->target));
        require(row->fresh == (freshrule_said)fresh_of(row->target) && row->stored == (freshrule_said)stored_of(row->target));
        require(row->unsteady == g_plain.marks[row->target]);
    }
}

static bool fits(uint32_t index, uint64_t number) {
    const uint8_t *bytes = g_input.proofs[index];
    if (bytes[1] % SAID == 1 || bytes[1] % SAID == 2) return false;
    return bytes[0] % SMALL == number && number >= g_result.doubt.from;
}

static void check_row(void) {
    freshrule_row row = freshrule_concerned(&g_result.doubt, g_proofs, PROOFS);
    freshrule_row wanted = {0, 0, 0};
    for (uint64_t number = SMALL; number-- > 0;) {
        for (uint32_t index = 0; index < PROOFS; index++) {
            if (g_result.verdict != FRESHRULE_DIFFERS || !fits(index, number)) continue;
            wanted.first = number;
            wanted.last = wanted.count == 0 ? number : wanted.last;
            wanted.count++;
        }
    }
    require(row.first == wanted.first && row.last == wanted.last && row.count == wanted.count);
}

static void check_doubt(void) {
    uint64_t most = g_night.oldest_answer > 1 ? g_night.oldest_answer : 1;
    if (g_result.verdict == FRESHRULE_DIFFERS) {
        require(g_result.doubt.from > 0 && g_result.doubt.from <= most && g_result.doubt.from <= g_past.trusted + 1u);
        return;
    }
    require(freshrule_kit_no_doubt(&g_result));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memset(&g_night, 0, sizeof g_night);
    if (size != 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    fill_lists();
    fill_rest();
    judge_plainly();
    freshrule_judge(&g_past, &g_night, &g_result);
    check_sums(&g_result);
    check_marks();
    check_doubt();
    check_row();
    g_again.next = g_past;
    freshrule_judge(&g_again.next, &g_night, &g_again);
    check_sums(&g_again);
    require(freshrule_kit_same_past(&g_again.next, &g_result.next) && freshrule_kit_same_doubt(&g_again.doubt, &g_result.doubt));
    return 0;
}
