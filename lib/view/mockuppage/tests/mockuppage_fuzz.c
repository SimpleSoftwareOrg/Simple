#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/mockuppage/tests/mockuppage_kit.h"

enum { FUZZ_STEPS_MAX = 64, FUZZ_KINDS = 7 };

typedef struct fuzz_snapshot {
    uint32_t count;
    uint32_t next;
    bool marking;
} fuzz_snapshot;

static const char *const fuzz_views[] = {"pair 1", "only 1", "only 2", "width 0", "width 390", "width 1440", "mark", "start"};
static const char *const fuzz_parts[] = {"m1_pay", "m2_pay", "m1_done", "m2_done", "m1_words", "LookLayer1", "m2Page", "m3_pay"};
static const char *const fuzz_texts[] = {"a", " ", "too small", "\"\\\n", "\xff\xfe", "", "b", "c"};
static mockuppage_remark fuzz_before_rows[MOCKUPPAGE_REMARKS_MAX];
static fuzz_snapshot fuzz_before;
static mockuppage_state fuzz_start_state;
static screenasks_book fuzz_start_book;
static answerbar_bar fuzz_start_bar;
static answerbar_decision fuzz_start_decision;
static bool fuzz_rows_dirty;
static bool fuzz_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static mockuppage_told step(uint32_t seed) {
    uint32_t choice = seed / FUZZ_KINDS % 8;
    switch (seed % FUZZ_KINDS) {
    case 0: return mockuppage_kit_look(fuzz_views[choice]);
    case 1: return mockuppage_kit_tap(fuzz_parts[choice]);
    case 2:
    case 3: return mockuppage_kit_place(fuzz_parts[choice], choice * 100, seed);
    case 4: return mockuppage_kit_keep(fuzz_texts[choice]);
    case 5: return mockuppage_kit_take(MOCKUPPAGE_PRESS_LEAVE, 0);
    default: return mockuppage_kit_take(MOCKUPPAGE_PRESS_DROP, choice);
    }
}

static void save_before(const mockuppage_state *state) {
    fuzz_before = (fuzz_snapshot){.count = state->count, .next = state->next, .marking = state->marking};
    if (fuzz_rows_dirty) {
        memcpy(fuzz_before_rows, state->rows, sizeof fuzz_before_rows);
        fuzz_rows_dirty = false;
    }
}

static void check_rows(const mockuppage_state *state) {
    require(state->count <= MOCKUPPAGE_REMARKS_MAX);
    for (uint32_t index = 0; index < state->count; index++) {
        const mockuppage_remark *row = &state->rows[index];
        require(row->number < state->next && (index == 0 || row->number > state->rows[index - 1].number));
        require(row->spot.variant >= 1 && row->spot.variant <= 2 && row->spot.width != 0 && row->text[0] != '\0');
    }
}

static void check_unchanged(const mockuppage_state *state) {
    require(state->count == fuzz_before.count);
    require(memcmp(state->rows, fuzz_before_rows, sizeof state->rows) == 0);
}

static void check_state(const mockuppage_state *state, mockuppage_told told) {
    require(state->screen < 3 && state->variant >= 1 && state->variant <= 2 && (state->second == 0 || state->second > state->variant));
    require(state->second == 0 || state->width == 0);
    require(state->next >= fuzz_before.next);
    if (told == MOCKUPPAGE_MOVED) require(!fuzz_before.marking || state->screen == 0);
    if (told != MOCKUPPAGE_KEPT && told != MOCKUPPAGE_DROPPED) check_unchanged(state);
    check_rows(state);
}

static void restore_state(mockuppage_state *state) {
    memcpy(state->rows, fuzz_start_state.rows, sizeof state->rows);
    memcpy(fuzz_before_rows, fuzz_start_state.rows, sizeof fuzz_before_rows);
    state->field = fuzz_start_state.field;
    state->count = fuzz_start_state.count;
    state->next = fuzz_start_state.next;
    state->variant = fuzz_start_state.variant;
    state->second = fuzz_start_state.second;
    state->screen = fuzz_start_state.screen;
    state->width = fuzz_start_state.width;
    state->window = fuzz_start_state.window;
    state->agreed = fuzz_start_state.agreed;
    state->note = fuzz_start_state.note;
    state->marking = fuzz_start_state.marking;
    state->writing = fuzz_start_state.writing;
    state->phone = fuzz_start_state.phone;
}

static void reset_round(mockuppage_kit *kit) {
    if (!fuzz_ready) {
        require(mockuppage_kit_round(2));
        fuzz_start_state = kit->state;
        memcpy(fuzz_before_rows, kit->state.rows, sizeof fuzz_before_rows);
        fuzz_start_book = kit->book;
        fuzz_start_bar = kit->bar;
        fuzz_start_decision = kit->decision;
        fuzz_rows_dirty = false;
        fuzz_ready = true;
        return;
    }
    restore_state(&kit->state);
    kit->book = fuzz_start_book;
    kit->bar = fuzz_start_bar;
    kit->decision = fuzz_start_decision;
    kit->given = (answerbar_given){0};
    kit->after = 0;
    fuzz_rows_dirty = false;
}

static void check_show(bool anew) {
    require(mockuppage_kit_show() == A2UI_VIEW_OK);
    if (anew) require(mockuppage_kit_can_be_sent_anew());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    mockuppage_kit *kit = mockuppage_kit_now();
    size_t limit = size < FUZZ_STEPS_MAX ? size : FUZZ_STEPS_MAX;
    reset_round(kit);
    for (size_t index = 0; index < limit; index++) {
        mockuppage_told told;
        save_before(&kit->state);
        told = step(data[index]);
        check_state(&kit->state, told);
        if (told == MOCKUPPAGE_KEPT || told == MOCKUPPAGE_DROPPED) fuzz_rows_dirty = true;
        require(kit->bar.remarks == mockuppage_new_remarks(&kit->state));
        if ((index & 7u) == 7u) check_show(false);
    }
    check_show(true);
    return 0;
}
