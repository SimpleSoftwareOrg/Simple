#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"

typedef stagetable_fault (*row_rule)(const stagetable *table, uint32_t index);

static bool in_table(const stagetable *table, stagetable_step step) {
    return stagetable_is_stage(step) && stagetable_row_of(table, step) != NULL;
}

static bool leads_right(const stagetable *table, stagetable_step step) {
    stagetable_step target = stagetable_target(table, step);
    return in_table(table, target) || (target >= STAGETABLE_CLOSED && target < STAGETABLE_THE_WORK);
}

static bool beside_right(const stagetable *table, const stagetable_step beside[STAGETABLE_BESIDE_MOST]) {
    for (uint32_t index = 0; index < STAGETABLE_BESIDE_MOST; index++) {
        if (beside[index] != STAGETABLE_NOWHERE && !in_table(table, beside[index])) return false;
    }
    return true;
}

static stagetable_fault answers_have_rows(const stagetable *table, uint32_t index) {
    const stagetable_row *row = stagetable_at(table, index);
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        if (row->follow[answer] == STAGETABLE_NOWHERE) return STAGETABLE_ANSWER_WITHOUT_ROW;
    }
    return row->undone == STAGETABLE_NOWHERE ? STAGETABLE_ANSWER_WITHOUT_ROW : STAGETABLE_SOUND;
}

static stagetable_fault shape_is_right(const stagetable *table, uint32_t index) {
    const stagetable_row *row = stagetable_at(table, index);
    bool right = in_table(table, row->stage) && stagetable_index(table, row->stage) == index;
    right = right && row->worker != STAGETABLE_NO_WORKER && leads_right(table, row->undone);
    right = right && beside_right(table, row->beside) && beside_right(table, row->beside_without_screen);
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) right = right && leads_right(table, row->follow[answer]);
    return right ? STAGETABLE_SOUND : STAGETABLE_WRONG_SHAPE;
}

static uint32_t targets(const stagetable *table, uint32_t index) {
    const stagetable_row *row = stagetable_at(table, index);
    uint32_t mask = 0;
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_step target = stagetable_target(table, row->follow[answer]);
        if (stagetable_is_stage(target)) mask |= 1u << stagetable_index(table, target);
    }
    return mask;
}

static stagetable_fault is_reached(const stagetable *table, uint32_t index) {
    uint32_t reached = 1;
    uint32_t before = 0;
    while (reached != before) {
        before = reached;
        for (uint32_t from = 0; from < stagetable_count(table); from++) {
            if ((reached >> from & 1u) != 0) reached |= targets(table, from);
        }
    }
    return (reached >> index & 1u) != 0 ? STAGETABLE_SOUND : STAGETABLE_NOT_REACHED;
}

static bool closes(const stagetable_row *row) {
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        if (row->follow[answer] == STAGETABLE_CLOSED) return true;
    }
    return false;
}

static stagetable_fault has_an_end(const stagetable *table, uint32_t index) {
    uint32_t ends = 0;
    uint32_t before = 1;
    while (ends != before) {
        before = ends;
        for (uint32_t from = 0; from < stagetable_count(table); from++) {
            if (closes(stagetable_at(table, from)) || (targets(table, from) & ends) != 0) ends |= 1u << from;
        }
    }
    return (ends >> index & 1u) != 0 ? STAGETABLE_SOUND : STAGETABLE_WITHOUT_END;
}

static stagetable_fault asks_once(const stagetable *table, uint32_t index) {
    const stagetable_row *row = stagetable_at(table, index);
    if (row->worker != STAGETABLE_PERSON) return STAGETABLE_SOUND;
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_step target = stagetable_target(table, row->follow[answer]);
        const stagetable_row *next = target == STAGETABLE_AGAIN ? row : stagetable_row_of(table, target);
        if (next != NULL && next->worker == STAGETABLE_PERSON && next->gets == row->gets) return STAGETABLE_ASKED_TWICE;
    }
    return STAGETABLE_SOUND;
}

static stagetable_fault check_has_a_name(const stagetable *table, uint32_t index) {
    const stagetable_row *row = stagetable_at(table, index);
    return row->worker == STAGETABLE_PROGRAM && row->doer[0] == '\0' ? STAGETABLE_CHECK_WITHOUT_NAME : STAGETABLE_SOUND;
}

static stagetable_fault silence_is_no_yes(const stagetable *table, uint32_t index) {
    const stagetable_row *row = stagetable_at(table, index);
    bool may_go_on = row->worker == STAGETABLE_PERSON && row->stage != STAGETABLE_APPROVAL;
    return row->silence_minutes != STAGETABLE_WAITS && !may_go_on ? STAGETABLE_SILENT_YES : STAGETABLE_SOUND;
}

stagetable_finding stagetable_sound(const stagetable *table) {
    static const row_rule rules[] = {answers_have_rows, shape_is_right,   is_reached,       has_an_end,
                                     asks_once,         check_has_a_name, silence_is_no_yes};
    uint32_t count = stagetable_count(table);
    if (table->own.count == 0 || table->own.count > STAGETABLE_ROWS_MOST || table->last.count > STAGETABLE_ROWS_MOST ||
        count > STAGETABLE_ROWS_MOST || !in_table(table, table->work)) {
        return (stagetable_finding){STAGETABLE_WRONG_SHAPE, STAGETABLE_NOWHERE};
    }
    for (size_t rule = 0; rule < sizeof rules / sizeof rules[0]; rule++) {
        for (uint32_t index = 0; index < count; index++) {
            stagetable_fault fault = rules[rule](table, index);
            if (fault != STAGETABLE_SOUND) return (stagetable_finding){fault, stagetable_at(table, index)->stage};
        }
    }
    return (stagetable_finding){STAGETABLE_SOUND, STAGETABLE_NOWHERE};
}
