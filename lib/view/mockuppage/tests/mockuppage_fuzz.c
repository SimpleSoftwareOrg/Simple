#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/mockuppage/tests/mockuppage_kit.h"

enum { FUZZ_STEPS_MAX = 64, FUZZ_KINDS = 7 };

static const char *const fuzz_views[] = {"pair 1", "only 1", "only 2", "width 0", "width 390", "width 1440", "mark", "start"};
static const char *const fuzz_parts[] = {"m1_pay", "m2_pay", "m1_done", "m2_done", "m1_words", "LookLayer1", "m2Page", "m3_pay"};
static const char *const fuzz_texts[] = {"a", " ", "too small", "\"\\\n", "\xff\xfe", "", "b", "c"};
static mockuppage_state fuzz_before;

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

static void check_rows(const mockuppage_state *state) {
    require(state->count <= MOCKUPPAGE_REMARKS_MAX);
    for (uint32_t index = 0; index < state->count; index++) {
        const mockuppage_remark *row = &state->rows[index];
        require(row->number < state->next && (index == 0 || row->number > state->rows[index - 1].number));
        require(row->spot.variant >= 1 && row->spot.variant <= 2 && row->spot.width != 0 && row->text[0] != '\0');
    }
}

static void check_state(const mockuppage_state *state, mockuppage_told told) {
    require(state->screen < 3 && state->variant >= 1 && state->variant <= 2 && (state->second == 0 || state->second > state->variant));
    require(state->second == 0 || state->width == 0);
    require(state->next >= fuzz_before.next);
    if (told == MOCKUPPAGE_MOVED) require(!fuzz_before.marking || state->screen == 0);
    if (told != MOCKUPPAGE_KEPT && told != MOCKUPPAGE_DROPPED) require(memcmp(state->rows, fuzz_before.rows, sizeof state->rows) == 0);
    check_rows(state);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    mockuppage_kit *kit = mockuppage_kit_now();
    require(mockuppage_kit_round(2));
    for (size_t index = 0; index < size && index < FUZZ_STEPS_MAX; index++) {
        mockuppage_told told;
        fuzz_before = kit->state;
        told = step(data[index]);
        check_state(&kit->state, told);
        require(kit->bar.remarks == mockuppage_new_remarks(&kit->state));
        require(mockuppage_kit_show() == A2UI_VIEW_OK && mockuppage_kit_can_be_sent_anew());
    }
    return 0;
}
