#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/guestmon/tests/kit.h"

enum { FUZZ_MAX_STEPS = 16, FUZZ_MAX_LINE = 192, FUZZ_MAX_OPS = 24 };

typedef struct gm_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t pos;
} gm_fuzz_cursor;

static char gm_fuzz_lines[FUZZ_MAX_STEPS][FUZZ_MAX_LINE];
static qmpsim_step gm_fuzz_steps[FUZZ_MAX_STEPS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void gm_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t gm_fuzz_byte(gm_fuzz_cursor *cursor) {
    if (cursor->pos >= cursor->size) {
        return 0u;
    }
    return cursor->data[cursor->pos++];
}

static size_t gm_fuzz_count_cmds(core_str_t rec) {
    size_t count = 0u;
    for (size_t idx = 0u; idx < rec.len; idx++) {
        if (rec.ptr[idx] == '\n') {
            count++;
        }
    }
    return count;
}

static qmpsim_step gm_fuzz_one_step(gm_fuzz_cursor *cursor, size_t idx) {
    static const char *const canned[] = {
        "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}",
        "{\"return\":{},\"id\":1}",
        "{\"return\":{},\"id\":2}",
        "{\"return\":{},\"id\":3}",
        "{\"error\":{\"class\":\"GenericError\",\"desc\":\"err\"},\"id\":2}",
        "{\"event\":\"STOP\"}",
        "{\"event\":\"SHUTDOWN\"}",
        "{\"event\":\"RESET\"}",
        "{\"event\":\"OTHER\"}",
        "{\"return\":{}}",
        "not json",
    };
    uint8_t pick = gm_fuzz_byte(cursor);
    if ((pick & 3u) == 0u) {
        uint8_t raw_len = (uint8_t)(gm_fuzz_byte(cursor) % 120u);
        for (size_t pos = 0u; pos < raw_len; pos++) {
            gm_fuzz_lines[idx][pos] = (char)gm_fuzz_byte(cursor);
        }
        return (qmpsim_step){QMPSIM_STEP_LINE, {gm_fuzz_lines[idx], raw_len}};
    }
    if ((pick & 15u) == 13u) {
        return (qmpsim_step){QMPSIM_STEP_CLOSE, {NULL, 0u}};
    }
    if ((pick & 15u) == 14u) {
        return (qmpsim_step){QMPSIM_STEP_NET_ERR, {NULL, 0u}};
    }
    return (qmpsim_step){QMPSIM_STEP_LINE, core_str_from_cstr(canned[pick % 11u])};
}

static void gm_fuzz_fill_steps(gm_fuzz_cursor *cursor) {
    for (size_t idx = 0u; idx < FUZZ_MAX_STEPS; idx++) {
        gm_fuzz_steps[idx] = gm_fuzz_one_step(cursor, idx);
    }
}

static uint32_t gm_fuzz_answers(void) {
    const kit_panel_state *state = guestmon_kit_state();
    uint32_t answers = 0u;
    for (uint32_t idx = 0u; idx < state->count; idx++) {
        uint16_t kind = state->events[idx].kind;
        if (kind == KIT_IN_DONE || kind == KIT_IN_SHOT_DONE || kind == KIT_IN_FAILED) {
            answers++;
        }
    }
    return answers;
}

static void gm_fuzz_push_one(gm_fuzz_cursor *cursor, uint64_t req_num, uint32_t *pushed) {
    uint8_t pick = (uint8_t)(gm_fuzz_byte(cursor) % 5u);
    bool sent = false;
    if (pick == 0u) {
        sent = guestmon_kit_push_move(req_num, (uint16_t)(gm_fuzz_byte(cursor) * 100u), 100u);
    } else if (pick == 1u) {
        sent = guestmon_kit_push_button(req_num, (uint8_t)(1u + (gm_fuzz_byte(cursor) % 3u)), 1u);
    } else if (pick == 2u) {
        sent = guestmon_kit_push_key(req_num, (uint16_t)(1u + (gm_fuzz_byte(cursor) % 64u)), 1u);
    } else if (pick == 3u) {
        guestmon_release wanted = {.request_num = req_num, .keep_space = (uint8_t)(gm_fuzz_byte(cursor) % 3u)};
        sent = guestmon_kit_deliver_raw(KIT_OUT_RELEASE, &wanted, sizeof wanted, false);
    } else {
        guestmon_kit.shot_mode = KIT_SHOT_WRITE_OK;
        guestmon_kit.shot_size = 64u;
        sent = guestmon_kit_push_shot(req_num);
    }
    if (sent) {
        (*pushed)++;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    gm_fuzz_cursor cursor = {data, size, 0u};
    uint32_t pushed = 0u;
    uint64_t next_req = 1u;
    gm_fuzz_fill_steps(&cursor);
    guestmon_kit_reset(gm_fuzz_steps, FUZZ_MAX_STEPS, 500u);
    gm_fuzz_require(guestmon_kit_start());
    for (uint32_t step = 0u; step < FUZZ_MAX_OPS; step++) {
        uint8_t action = gm_fuzz_byte(&cursor);
        if ((action % 3u) == 0u) {
            gm_fuzz_push_one(&cursor, next_req++, &pushed);
        } else if ((action % 3u) == 1u) {
            guestmon_kit_advance(250u);
        }
        size_t before = gm_fuzz_count_cmds(guestmon_kit_recorded());
        guestmon_kit_turn();
        size_t after = gm_fuzz_count_cmds(guestmon_kit_recorded());
        gm_fuzz_require(after - before <= 1u);
        gm_fuzz_require(guestmon_kit.send_count_when_down == 0u);
    }
    guestmon_kit_advance(1000u);
    guestmon_kit_turn();
    gm_fuzz_require(guestmon_kit_run());
    uint32_t in_flight = guestmon_in_flight(&guestmon_kit.monitor) ? 1u : 0u;
    gm_fuzz_require(gm_fuzz_answers() + in_flight == pushed);
    return 0;
}
