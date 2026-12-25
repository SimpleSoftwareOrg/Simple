#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/slotpick/tests/slotpick_kit.h"

enum { NOW_S = 10000, COUNTS = SLOTPICK_SLOTS + 2, FIGURES = 4 };

enum { LINE_OWN = 3, LINE_NEW, LINE_MODES, LINE_OTHER, LINE_KEPT, LINE_BUSY, LINE_NONE };

typedef struct fuzz_row {
    uint64_t figures[FIGURES];
} fuzz_row;

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
} fuzz_input;

static slotpick_kit_case g_case;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_input *input) {
    if (input->size == 0) return 0;
    input->size--;
    return *input->data++;
}

static void read_question(fuzz_input *input) {
    slotpick_question *question = &g_case.question;
    uint8_t flags = next_byte(input);
    slotpick_kit_begin(&g_case);
    question->use = flags % 8 == 7 ? SLOTPICK_LANDING : SLOTPICK_LOOK;
    question->room = (flags & 8u) != 0;
    question->modes = (flags & 16u) != 0 ? 2 : 1;
    question->project = next_byte(input) % 4;
    question->trust_group = next_byte(input) % 3;
    question->engine = slotpick_kit_digest(next_byte(input) % 3);
    question->tree = slotpick_kit_digest(next_byte(input) % 4);
}

static void read_slot(fuzz_input *input, uint32_t index) {
    static const uint64_t used[] = {NOW_S, NOW_S - 59, NOW_S - 60, NOW_S - 61, NOW_S - 3599, NOW_S - 3600, NOW_S - 3601, NOW_S + 5};
    slotpick_slot *slot = &g_case.slots[index];
    uint8_t flags = next_byte(input);
    uint8_t marks = next_byte(input);
    slot->project = flags % 4;
    slot->busy = (flags & 4u) != 0;
    slot->modes = (flags & 8u) != 0 ? 2 : 1;
    slot->used_s = used[flags / 32];
    slot->trust_group = marks % 3;
    slot->engine = slotpick_kit_digest(marks / 3 % 3);
    slot->tree = slotpick_kit_digest(marks / 9 % 4);
    g_case.question.differ[index] = next_byte(input) % 4;
}

static bool fits(const slotpick_slot *slot) {
    const slotpick_question *question = &g_case.question;
    bool known = slot->project != 0 && slot->trust_group != 0 && slot->engine.bytes[0] != 0;
    return known && slot->trust_group == question->trust_group && slot->engine.bytes[0] == question->engine.bytes[0];
}

static bool project_can_spare(const slotpick_slot *wanted) {
    uint32_t slots = 0;
    bool lately = false;
    for (uint32_t index = 0; index < g_case.count; index++) {
        const slotpick_slot *slot = &g_case.slots[index];
        if (!fits(slot) || slot->project != wanted->project) continue;
        lately = lately || slot->busy || slot->used_s + 3600 > NOW_S;
        slots++;
    }
    return slots > 1 || !lately;
}

static uint64_t line_of(const slotpick_slot *slot) {
    if (slot->busy && slot->project == 0) return LINE_BUSY;
    if (!fits(slot)) return LINE_NONE;
    if (slot->busy) return LINE_BUSY;
    if (slot->project == g_case.question.project) return slot->modes == g_case.question.modes ? LINE_OWN : LINE_MODES;
    return slot->used_s + 60 <= NOW_S && project_can_spare(slot) ? LINE_OTHER : LINE_KEPT;
}

static bool row_before(const fuzz_row *left, const fuzz_row *right) {
    for (uint32_t index = 0; index < FIGURES; index++) {
        if (left->figures[index] != right->figures[index]) return left->figures[index] < right->figures[index];
    }
    return false;
}

static fuzz_row row_of(uint32_t index) {
    const slotpick_slot *slot = &g_case.slots[index];
    uint8_t tree = slot->tree.bytes[0];
    bool same = tree != 0 && tree == g_case.question.tree.bytes[0];
    return (fuzz_row){{line_of(slot), same ? 0 : g_case.question.differ[index], slot->used_s, index}};
}

static fuzz_row smallest_row(void) {
    static const fuzz_row new_one = {{LINE_NEW, 0, 0, 0}};
    fuzz_row smallest = {{LINE_NONE, UINT64_MAX, 0, 0}};
    uint32_t slots = 0;
    for (uint32_t index = 0; index < g_case.count; index++) {
        fuzz_row row = row_of(index);
        if (row_before(&row, &smallest)) smallest = row;
        if (g_case.slots[index].project != 0 || g_case.slots[index].busy) slots++;
    }
    return g_case.question.room && slots < 16 && row_before(&new_one, &smallest) ? new_one : smallest;
}

static void check_model(const slotpick_answer *answer) {
    static const slotpick_answer words[] = {
        [LINE_OWN] = {SLOTPICK_TAKE, SLOTPICK_OWN_PROJECT, 0},          [LINE_NEW] = {SLOTPICK_NEW, SLOTPICK_NO_WARM_ONE, 0},
        [LINE_MODES] = {SLOTPICK_TAKE, SLOTPICK_OTHER_MODES, 0},        [LINE_OTHER] = {SLOTPICK_TAKE, SLOTPICK_OTHER_PROJECT, 0},
        [LINE_KEPT] = {SLOTPICK_WAIT, SLOTPICK_KEPT_FOR_OTHERS, 0},     [LINE_BUSY] = {SLOTPICK_WAIT, SLOTPICK_ALL_BUSY, 0},
        [LINE_NONE] = {SLOTPICK_WAIT, SLOTPICK_NONE_FITS, 0},
    };
    fuzz_row row = smallest_row();
    const slotpick_answer *word = &words[row.figures[0]];
    require(answer->kind == word->kind && answer->reason == word->reason);
    require(answer->slot == (word->kind == SLOTPICK_TAKE ? row.figures[3] : SLOTPICK_NO_SLOT));
}

static void check_taken(const slotpick_answer *answer) {
    if (answer->kind != SLOTPICK_TAKE) return;
    require(answer->slot < g_case.count);
    require(!g_case.slots[answer->slot].busy && fits(&g_case.slots[answer->slot]));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size};
    uint32_t count = next_byte(&input) % COUNTS;
    slotpick_table table = {count > SLOTPICK_SLOTS ? NULL : g_case.slots, count};
    slotpick_answer answer;
    read_question(&input);
    for (uint32_t index = 0; index < count && index < SLOTPICK_SLOTS; index++) read_slot(&input, index);
    g_case.count = count;
    answer = slotpick_choose(&table, &g_case.question);
    check_taken(&answer);
    if (g_case.question.use == SLOTPICK_LANDING) {
        require(answer.kind == SLOTPICK_NEW && answer.reason == SLOTPICK_FOR_LANDING && answer.slot == SLOTPICK_NO_SLOT);
        return 0;
    }
    if (count > SLOTPICK_SLOTS) {
        require(answer.kind == SLOTPICK_WAIT && answer.reason == SLOTPICK_TOO_MANY);
        return 0;
    }
    check_model(&answer);
    return 0;
}
