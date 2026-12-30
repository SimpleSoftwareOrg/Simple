#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/uiscreens/tests/uilook.h"

enum { FUZZ_INPUT_MAX = 256, FUZZ_CALLS_MAX = 8, FUZZ_ROOM_STEP = 16, FUZZ_FULL_REST = 15 };

static const uint64_t FUZZ_SESSION = UINT64_C(0x0123456789abcdef);

typedef struct fuzz_state {
    uilook_state look;
    a2ui_press_t press[UISCREENS_SLOTS];
    bool named[UISCREENS_SLOTS];
} fuzz_state;

static uilook_room fuzz_room;
static uiscreens fuzz_screens;
static fuzz_state fuzz_data;
static char fuzz_unit[UISCREENS_UNIT_ROOM];
static uint32_t fuzz_input[UISCREENS_SLOTS];
static uint32_t fuzz_last[UISCREENS_SLOTS];
static bool fuzz_seen[UISCREENS_SLOTS];
static bool fuzz_answered[UISCREENS_SLOTS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static a2ui_view_rc_t fuzz_render(const uiscreens_draw *draw) {
    const fuzz_state *held = draw->state;
    return held == NULL ? A2UI_VIEW_BAD_ARG : uilook_draw(&held->look, draw);
}

static bool fuzz_get_answered(const void *raw, uint32_t slot, a2ui_press_t *press) {
    const fuzz_state *held = raw;
    *press = held->press[slot];
    return held->named[slot];
}

static const uiscreens_look fuzz_look = {.render = fuzz_render, .answered = fuzz_get_answered};

static void fuzz_refresh(void) {
    memset(fuzz_answered, 0, sizeof fuzz_answered);
    uiscreens_refresh(&fuzz_screens, &fuzz_data, sizeof fuzz_data);
}

static void fuzz_check_unit(uint32_t slot, core_str_t bytes) {
    a2ui_press_t press = {0u, 0u};
    fuzz_require(!fuzz_answered[slot]);
    if (!a2ui_answered_of(bytes, &press)) return;
    fuzz_require(fuzz_data.named[slot]);
    fuzz_require(press.session == FUZZ_SESSION && press.input == fuzz_input[slot]);
    fuzz_require(!fuzz_seen[slot] || press.input > fuzz_last[slot]);
    fuzz_seen[slot] = true;
    fuzz_last[slot] = press.input;
    fuzz_answered[slot] = true;
}

static void fuzz_drain(uint32_t slot, uint32_t rest) {
    uint32_t limit = rest == FUZZ_FULL_REST ? UISCREENS_UNIT_MAX : rest * FUZZ_ROOM_STEP;
    for (uint32_t calls = 0u; ; calls++) {
        uiscreens_out out = {.bytes = fuzz_unit, .cap = sizeof fuzz_unit, .room = limit};
        uiscreens_rc said = uiscreens_next(&fuzz_screens, slot, &out);
        if (said != UISCREENS_UNIT) {
            fuzz_require(out.len == 0u);
            fuzz_require(!(fuzz_answered[slot] && said == UISCREENS_ROOM));
            if (rest == FUZZ_FULL_REST && fuzz_data.named[slot]) {
                fuzz_require(said == UISCREENS_NONE && fuzz_seen[slot] && fuzz_last[slot] == fuzz_input[slot]);
            }
            return;
        }
        fuzz_require(calls < FUZZ_CALLS_MAX);
        fuzz_check_unit(slot, (core_str_t){out.bytes, out.len});
    }
}

static void fuzz_step(uint8_t byte) {
    uint32_t kind = (uint32_t)byte & 3u;
    uint32_t slot = ((uint32_t)byte >> 2u) & 3u;
    uint32_t rest = (uint32_t)byte >> 4u;
    if (kind == 0u) {
        fuzz_input[slot]++;
        fuzz_data.named[slot] = true;
        fuzz_data.press[slot] = (a2ui_press_t){FUZZ_SESSION, fuzz_input[slot]};
        fuzz_refresh();
        return;
    }
    if (kind == 1u) {
        fuzz_data.look.count += rest;
        fuzz_data.look.second = rest & 1u;
        fuzz_refresh();
        return;
    }
    if (kind == 2u) {
        fuzz_drain(slot, rest);
        return;
    }
    fuzz_data.named[slot] = false;
    fuzz_answered[slot] = false;
    uiscreens_reset(&fuzz_screens, slot);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (data == NULL || size > FUZZ_INPUT_MAX) return 0;
    memset(&fuzz_data, 0, sizeof fuzz_data);
    memset(fuzz_input, 0, sizeof fuzz_input);
    memset(fuzz_last, 0, sizeof fuzz_last);
    memset(fuzz_seen, 0, sizeof fuzz_seen);
    memset(fuzz_answered, 0, sizeof fuzz_answered);
    fuzz_require(uilook_init(&fuzz_room, &fuzz_screens, &fuzz_look, UILOOK_SURFACES));
    for (size_t place = 0u; place < size; place++) fuzz_step(data[place]);
    return 0;
}
