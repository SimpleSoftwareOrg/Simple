#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/draw/ink/ink.h"

enum {
    INK_FUZZ_GUARD = 16,
    INK_FUZZ_DIM_MAX = 32,
    INK_FUZZ_CELL_CAP = INK_FUZZ_DIM_MAX * INK_FUZZ_DIM_MAX,
    INK_FUZZ_ROW_CAP = INK_FUZZ_DIM_MAX + INK_FUZZ_GUARD,
    INK_FUZZ_OPS_MAX = 64,
    INK_FUZZ_CANARY_COVER = 0x5A5A5A5A,
    INK_FUZZ_CANARY_REM = 0x3C3C3C3C
};

typedef struct ink_fuzz_reader {
    const uint8_t *bytes;
    size_t size;
    size_t offset;
} ink_fuzz_reader;

typedef struct ink_fuzz_sink_state {
    uint32_t expected_width;
    uint32_t expected_height;
    uint32_t next_row;
} ink_fuzz_sink_state;

static ink_cell ink_fuzz_cells[INK_FUZZ_CELL_CAP + 2 * INK_FUZZ_GUARD];
static uint8_t ink_fuzz_row_buf[INK_FUZZ_ROW_CAP];

static uint8_t ink_fuzz_u8(ink_fuzz_reader *reader) {
    if (reader->offset >= reader->size) {
        return 0;
    }
    uint8_t value = reader->bytes[reader->offset];
    reader->offset = reader->offset + 1u;
    return value;
}

static int32_t ink_fuzz_i32(ink_fuzz_reader *reader) {
    uint32_t val = 0u;
    val |= (uint32_t)ink_fuzz_u8(reader);
    val |= (uint32_t)ink_fuzz_u8(reader) << 8u;
    val |= (uint32_t)ink_fuzz_u8(reader) << 16u;
    val |= (uint32_t)ink_fuzz_u8(reader) << 24u;
    int32_t signed_val = 0;
    memcpy(&signed_val, &val, sizeof signed_val);
    return signed_val;
}

static int32_t ink_fuzz_coord(ink_fuzz_reader *reader) {
    uint8_t mode = ink_fuzz_u8(reader) & 3u;
    if (mode == 0u) {
        return ink_fuzz_i32(reader) % 4194305;
    }
    if (mode == 1u) {
        return (ink_fuzz_i32(reader) % 8192) - 4096;
    }
    if (mode == 2u) {
        return (ink_fuzz_u8(reader) & 1u) != 0u ? 4194304 : -4194304;
    }
    return ink_fuzz_i32(reader);
}

static ink_point ink_fuzz_point(ink_fuzz_reader *reader) {
    ink_point point = {ink_fuzz_coord(reader), ink_fuzz_coord(reader)};
    return point;
}

static void ink_fuzz_known_code(ink_code code) {
    if ((uint32_t)code > (uint32_t)INK_REFUSED_FINISHED) {
        abort();
    }
}

static void ink_fuzz_set_canaries(size_t used) {
    for (size_t index = 0u; index < (size_t)INK_FUZZ_GUARD; index++) {
        ink_fuzz_cells[index].cover = INK_FUZZ_CANARY_COVER;
        ink_fuzz_cells[index].rem = INK_FUZZ_CANARY_REM;
        ink_fuzz_cells[INK_FUZZ_GUARD + used + index].cover = INK_FUZZ_CANARY_COVER;
        ink_fuzz_cells[INK_FUZZ_GUARD + used + index].rem = INK_FUZZ_CANARY_REM;
    }
}

static void ink_fuzz_check_canaries(size_t used) {
    for (size_t index = 0u; index < (size_t)INK_FUZZ_GUARD; index++) {
        if (ink_fuzz_cells[index].cover != INK_FUZZ_CANARY_COVER ||
            ink_fuzz_cells[index].rem != INK_FUZZ_CANARY_REM) {
            abort();
        }
        if (ink_fuzz_cells[INK_FUZZ_GUARD + used + index].cover != INK_FUZZ_CANARY_COVER ||
            ink_fuzz_cells[INK_FUZZ_GUARD + used + index].rem != INK_FUZZ_CANARY_REM) {
            abort();
        }
    }
}

static bool ink_fuzz_emit(void *context, uint32_t row, const uint8_t *coverage, size_t width) {
    ink_fuzz_sink_state *state = context;
    if (row != state->next_row || width != (size_t)state->expected_width || row >= state->expected_height) {
        abort();
    }
    for (size_t col = 0u; col < width; col++) {
        if ((uint32_t)coverage[col] > 255u) {
            abort();
        }
    }
    state->next_row = state->next_row + 1u;
    return true;
}

static ink_code ink_fuzz_step(ink_fuzz_reader *reader, ink_work *work) {
    uint8_t opcode = ink_fuzz_u8(reader) & 3u;
    if (opcode == 0u) {
        return ink_move(work, ink_fuzz_point(reader));
    }
    if (opcode == 1u) {
        return ink_line(work, ink_fuzz_point(reader));
    }
    if (opcode == 2u) {
        ink_point ctrl = ink_fuzz_point(reader);
        return ink_quad(work, ctrl, ink_fuzz_point(reader));
    }
    ink_point first = ink_fuzz_point(reader);
    ink_point second = ink_fuzz_point(reader);
    return ink_cubic(work, first, second, ink_fuzz_point(reader));
}

static void ink_fuzz_check_bounds(size_t used) {
    for (size_t index = 0u; index < used; index++) {
        int32_t cover = ink_fuzz_cells[INK_FUZZ_GUARD + index].cover;
        int32_t remain = ink_fuzz_cells[INK_FUZZ_GUARD + index].rem;
        if (cover < -INK_COVER_ABS_MAX || cover > INK_COVER_ABS_MAX) {
            abort();
        }
        if (remain < 0 || remain >= INK_REM_BASE) {
            abort();
        }
    }
}

static ink_code ink_fuzz_play_ops(ink_fuzz_reader *reader, ink_work *work) {
    uint32_t ops = (uint32_t)(ink_fuzz_u8(reader) % (uint8_t)INK_FUZZ_OPS_MAX);
    ink_code latched = INK_OK;
    for (uint32_t index = 0u; index < ops; index++) {
        ink_code status = ink_fuzz_step(reader, work);
        ink_fuzz_known_code(status);
        if (latched != INK_OK && status != latched) {
            abort();
        }
        if (latched == INK_OK && status != INK_OK) {
            latched = status;
        }
    }
    return latched;
}

static void ink_fuzz_run_path(ink_fuzz_reader *reader, const ink_box *box) {
    size_t used = (size_t)box->width * (size_t)box->height;
    ink_fuzz_set_canaries(used);
    ink_work work;
    ink_code status = ink_begin(&work, box, ink_fuzz_cells + INK_FUZZ_GUARD, used);
    ink_fuzz_known_code(status);
    if (status != INK_OK) {
        ink_fuzz_check_canaries(used);
        return;
    }
    ink_code latched = ink_fuzz_play_ops(reader, &work);
    ink_fuzz_check_bounds(used);
    ink_fuzz_sink_state state = {box->width, box->height, 0u};
    ink_sink sink = {ink_fuzz_emit, &state, ink_fuzz_row_buf, (size_t)box->width};
    status = ink_end(&work, &sink);
    ink_fuzz_known_code(status);
    if (latched != INK_OK && (status != latched || state.next_row != 0u)) {
        abort();
    }
    if (status == INK_OK && state.next_row != box->height) {
        abort();
    }
    ink_fuzz_check_canaries(used);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ink_fuzz_reader reader = {data, size, 0u};
    uint32_t width = (uint32_t)(ink_fuzz_u8(&reader) % (uint8_t)INK_FUZZ_DIM_MAX) + 1u;
    uint32_t height = (uint32_t)(ink_fuzz_u8(&reader) % (uint8_t)INK_FUZZ_DIM_MAX) + 1u;
    int32_t left = (ink_fuzz_i32(&reader) % 33000) - 16500;
    int32_t top = (ink_fuzz_i32(&reader) % 33000) - 16500;
    ink_box box = {left, top, width, height};
    ink_fuzz_run_path(&reader, &box);
    return 0;
}
