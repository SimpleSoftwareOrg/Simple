#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/viewerscreens/tests/viewerlook.h"

enum { FUZZ_INPUT_MAX = 256, FUZZ_CALLS_MAX = 8, FUZZ_ROOM_STEP = 16, FUZZ_FULL_REST = 15, FUZZ_SLOTS = 4 };

static const uint64_t FUZZ_SESSION = UINT64_C(0x0123456789abcdef);
static const uint64_t FUZZ_MARKS[VIEWERLOOK_SURFACES] = {VIEWERLOOK_MARK_MAIN, VIEWERLOOK_MARK_SECOND};
static const char *FUZZ_LAYOUTS[4] = {"main", "panel", "high", "static"};

static viewerlook_room fuzz_room;
static viewerscreens fuzz_screens;
static viewerlook_state fuzz_state;
static char fuzz_unit[VIEWERSCREENS_UNIT_ROOM];
static uint32_t fuzz_input[FUZZ_SLOTS];
static uint32_t fuzz_last[FUZZ_SLOTS];
static bool fuzz_seen[FUZZ_SLOTS];
static bool fuzz_answered[FUZZ_SLOTS];
static uint64_t fuzz_person[FUZZ_SLOTS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_check_unit(uint32_t slot, core_str_t bytes) {
    a2ui_press_t press = {0u, 0u};
    if (!a2ui_answered_of(bytes, &press)) return;
    fuzz_require(!fuzz_answered[slot]);
    fuzz_require(fuzz_state.named[slot]);
    fuzz_require(fuzz_state.named_person[slot] == fuzz_person[slot]);
    fuzz_require(press.session == FUZZ_SESSION && press.input == fuzz_input[slot]);
    fuzz_require(!fuzz_seen[slot] || press.input > fuzz_last[slot]);
    fuzz_seen[slot] = true;
    fuzz_last[slot] = press.input;
    fuzz_answered[slot] = true;
}

static void fuzz_drain(uint32_t slot, uint32_t rest) {
    uint32_t limit = rest == FUZZ_FULL_REST ? VIEWERSCREENS_UNIT_MAX : rest * FUZZ_ROOM_STEP;
    for (uint32_t calls = 0u; ; calls++) {
        viewerscreens_out out = {.bytes = fuzz_unit, .cap = sizeof fuzz_unit, .room = limit};
        viewerscreens_rc said = viewerscreens_next(&fuzz_screens, slot, &out);
        if (said != VIEWERSCREENS_UNIT) {
            fuzz_require(out.len == 0u);
            fuzz_require(!(fuzz_answered[slot] && said == VIEWERSCREENS_ROOM));
            return;
        }
        fuzz_require(calls < FUZZ_CALLS_MAX);
        fuzz_check_unit(slot, (core_str_t){out.bytes, out.len});
    }
}

static void fuzz_join(uint32_t slot, uint32_t rest) {
    viewerscreens_viewer viewer;
    fuzz_person[slot] = 1u + (rest & 7u);
    viewer = (viewerscreens_viewer){
        .person = fuzz_person[slot],
        .layout = core_str_from_cstr(FUZZ_LAYOUTS[rest & 3u])
    };
    fuzz_state.named[slot] = false;
    fuzz_seen[slot] = false;
    fuzz_answered[slot] = false;
    fuzz_last[slot] = 0u;
    fuzz_require(viewerscreens_join(&fuzz_screens, slot, &viewer));
}

static void fuzz_press(uint32_t slot) {
    viewerscreens_step step = {.state = &fuzz_state, .bytes = sizeof fuzz_state, .changed = 0u};
    if (!viewerscreens_active(&fuzz_screens, slot)) return;
    fuzz_input[slot]++;
    fuzz_state.named[slot] = true;
    fuzz_state.named_person[slot] = fuzz_person[slot];
    fuzz_state.press[slot] = (a2ui_press_t){FUZZ_SESSION, fuzz_input[slot]};
    fuzz_answered[slot] = false;
    viewerscreens_refresh(&fuzz_screens, slot, &step);
}

static void fuzz_refresh_all(uint32_t rest) {
    uint64_t changed = (rest & 1u) != 0u ? FUZZ_MARKS[0] : 0u;
    viewerscreens_step step;
    changed |= (rest & 2u) != 0u ? FUZZ_MARKS[1] : 0u;
    fuzz_state.count += rest;
    fuzz_state.second = rest & 1u;
    fuzz_state.second_count += rest;
    memset(fuzz_answered, 0, sizeof fuzz_answered);
    step = (viewerscreens_step){.state = &fuzz_state, .bytes = sizeof fuzz_state, .changed = changed};
    viewerscreens_refresh_all(&fuzz_screens, &step);
}

static void fuzz_step(uint8_t byte) {
    uint32_t kind = (uint32_t)byte & 3u;
    uint32_t slot = ((uint32_t)byte >> 2u) & 3u;
    uint32_t rest = (uint32_t)byte >> 4u;
    if (kind == 0u) {
        fuzz_press(slot);
        return;
    }
    if (kind == 1u) {
        fuzz_refresh_all(rest);
        return;
    }
    if (kind == 2u) {
        fuzz_drain(slot, rest);
        return;
    }
    if ((rest & 1u) != 0u) {
        fuzz_join(slot, rest);
        return;
    }
    fuzz_state.named[slot] = false;
    fuzz_answered[slot] = false;
    viewerscreens_leave(&fuzz_screens, slot);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    viewerlook_setup setup = {
        .look = &viewerlook_answered_look,
        .surface_marks = FUZZ_MARKS,
        .slot_count = FUZZ_SLOTS,
        .surface_count = VIEWERLOOK_SURFACES
    };
    if (data == NULL || size > FUZZ_INPUT_MAX) return 0;
    memset(&fuzz_state, 0, sizeof fuzz_state);
    memset(fuzz_input, 0, sizeof fuzz_input);
    memset(fuzz_last, 0, sizeof fuzz_last);
    memset(fuzz_seen, 0, sizeof fuzz_seen);
    memset(fuzz_answered, 0, sizeof fuzz_answered);
    memset(fuzz_person, 0, sizeof fuzz_person);
    fuzz_require(viewerlook_init(&fuzz_room, &fuzz_screens, &setup));
    for (size_t place = 0u; place < size; place++) fuzz_step(data[place]);
    return 0;
}
