#include "lib/ds/stagetable/tests/stagetable_kit.h"

#include <stdlib.h>
#include <string.h>

enum { FALSE_STEPS = 3, PURSES = FALSE_STEPS + 1 };

static const stagetable_answer all_answers[STAGETABLE_ANSWERS] = {
    STAGETABLE_DONE,          STAGETABLE_BACK,  STAGETABLE_UP,         STAGETABLE_QUESTION,  STAGETABLE_WORK_FAULT,
    STAGETABLE_OUTSIDE_FAULT, STAGETABLE_LIMIT, STAGETABLE_IMPOSSIBLE, STAGETABLE_NO_CHANGE,
};

typedef struct walkers {
    uint64_t at[PURSES];
} walkers;

uint32_t stagetable_kit_count(const stagetable *table) {
    return table->own.count + table->last.count;
}

const stagetable_row *stagetable_kit_row(const stagetable *table, uint32_t index) {
    if (index < table->own.count) return table->own.rows + index;
    return table->last.rows + (index - table->own.count);
}

void stagetable_kit_take(stagetable_kit_copy *copy, stagetable_kind kind) {
    const stagetable *table = stagetable_of(kind);
    memset(copy, 0, sizeof *copy);
    if (table == NULL || stagetable_kit_count(table) > STAGETABLE_KIT_ROOM) abort();
    for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
        copy->rows[index] = *stagetable_kit_row(table, index);
    }
    copy->table = *table;
    copy->table.own = (stagetable_rows){copy->rows, stagetable_kit_count(table)};
    copy->table.last = (stagetable_rows){copy->rows, 0};
}

stagetable_row *stagetable_kit_find(stagetable_kit_copy *copy, stagetable_step stage) {
    for (uint32_t index = 0; index < copy->table.own.count; index++) {
        if (copy->rows[index].stage == stage) return &copy->rows[index];
    }
    abort();
}

static uint64_t bit(stagetable_step stage) {
    return stagetable_is_stage(stage) ? UINT64_C(1) << stage : 0;
}

static uint64_t onward(const stagetable *table, stagetable_step stage) {
    uint64_t reached = bit(stagetable_undone(table, stage));
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        reached |= bit(stagetable_next(table, stage, all_answers[answer]));
    }
    return reached;
}

bool stagetable_kit_only_through(const stagetable *table, stagetable_step target, stagetable_step gate) {
    uint64_t reached = bit(stagetable_kit_row(table, 0)->stage);
    for (uint32_t round = 0; round < stagetable_kit_count(table); round++) {
        for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
            stagetable_step stage = stagetable_kit_row(table, index)->stage;
            if ((reached & bit(stage)) != 0 && stage != gate) reached |= onward(table, stage);
        }
    }
    return (reached & bit(gate)) != 0 && (reached & bit(target)) == 0;
}

stagetable_step stagetable_kit_wait(const stagetable *table, stagetable_step stage, uint32_t minutes) {
    uint32_t silence = stagetable_silence(table, stage);
    if (silence == STAGETABLE_WAITS || minutes < silence) return stage;
    return stagetable_next(table, stage, STAGETABLE_DONE);
}

static bool is_free(stagetable_answer answer, stagetable_step next) {
    return answer == STAGETABLE_DONE || (answer == STAGETABLE_NO_CHANGE && stagetable_is_stage(next));
}

static void go(walkers *after, stagetable_step stage, stagetable_step next, uint32_t purse) {
    if (next == STAGETABLE_CLOSED || next == STAGETABLE_GOES_UP) return;
    after->at[purse] |= bit(stagetable_is_stage(next) ? next : stage);
}

static void step_on(const stagetable *table, stagetable_step stage, uint32_t purse, walkers *after) {
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_step next = stagetable_next(table, stage, all_answers[answer]);
        if (is_free(all_answers[answer], next)) {
            go(after, stage, next, purse);
        } else if (purse > 0) {
            go(after, stage, next, purse - 1);
        }
    }
    if (purse > 0) go(after, stage, stagetable_undone(table, stage), purse - 1);
}

static walkers one_step(const stagetable *table, const walkers *before) {
    walkers after = {{0}};
    for (uint32_t purse = 0; purse < PURSES; purse++) {
        for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
            stagetable_step stage = stagetable_kit_row(table, index)->stage;
            if ((before->at[purse] & bit(stage)) != 0) step_on(table, stage, purse, &after);
        }
    }
    return after;
}

bool stagetable_kit_walk_ends(const stagetable *table, uint32_t steps) {
    walkers now = {{0}};
    uint64_t left = 0;
    for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
        now.at[FALSE_STEPS] |= bit(stagetable_kit_row(table, index)->stage);
    }
    for (uint32_t step = 0; step < steps; step++) now = one_step(table, &now);
    for (uint32_t purse = 0; purse < PURSES; purse++) left |= now.at[purse];
    return left == 0;
}
