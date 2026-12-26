#include "lib/view/facelist/src/face_detail_internal.h"
#include "lib/view/facelist/src/face_list_clean.h"

enum {
    FACE_DETAIL_ELLIPSIS_BYTES = 3,
    FACE_DETAIL_NAME_CUT = FACE_DETAIL_NAME_BYTES - FACE_DETAIL_ELLIPSIS_BYTES
};

typedef struct face_detail_name_state {
    core_buf_t *out;
    size_t fit_len;
    uint32_t prev_code;
    bool space;
    bool flag_odd;
    bool over;
    uint8_t reserved[1];
} face_detail_name_state;

static const char face_detail_ellipsis[] = "\xE2\x80\xA6";

static core_str_t face_detail_name_bytes(face_list_sign sign) {
    if (sign.kind == FACE_LIST_BROKEN) {
        return core_str_from_cstr("?");
    }
    return sign.bytes;
}

static void face_detail_name_note_code(face_detail_name_state *state, face_list_sign sign) {
    if (sign.kind != FACE_LIST_SEEN) {
        state->prev_code = 0;
        state->flag_odd = false;
        return;
    }
    bool is_flag = face_list_sign_is_flag(sign.code);
    state->flag_odd = is_flag ? !state->flag_odd : false;
    state->prev_code = sign.code;
}

static void face_detail_name_emit(face_detail_name_state *state, face_list_sign sign) {
    core_str_t emit = face_detail_name_bytes(sign);
    size_t used = core_buf_len(state->out);
    size_t gap = (state->space && used > 0) ? 1 : 0;
    if (state->space || !face_list_sign_joins(state->prev_code, sign, state->flag_odd)) {
        if (used <= FACE_DETAIL_NAME_CUT) state->fit_len = used;
    }
    if (used + gap + emit.len > FACE_DETAIL_NAME_BYTES) {
        state->over = true;
        return;
    }
    if (gap > 0) core_buf_put_char(state->out, ' ');
    state->space = false;
    core_buf_put_str(state->out, emit);
    face_detail_name_note_code(state, sign);
}

static void face_detail_name_step(face_detail_name_state *state, face_list_sign sign) {
    if (sign.kind == FACE_LIST_SPACE) {
        state->space = true;
        state->prev_code = 0;
        state->flag_odd = false;
        return;
    }
    if (sign.kind == FACE_LIST_LEFT_OUT) {
        return;
    }
    face_detail_name_emit(state, sign);
}

static core_str_t face_detail_name_clean(core_str_t raw, char room[FACE_DETAIL_NAME_BYTES + 1]) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, room, FACE_DETAIL_NAME_BYTES + 1)) {
        return (core_str_t){NULL, 0};
    }
    face_detail_name_state state = {.out = &buffer};
    size_t place = 0;
    while (place < raw.len && !state.over) {
        face_list_sign sign = face_list_read_sign(raw, place, true);
        place += sign.bytes.len;
        face_detail_name_step(&state, sign);
    }
    if (state.over) {
        core_buf_truncate(&buffer, state.fit_len);
        if (state.fit_len > 0) core_buf_put_str(&buffer, core_str_from_cstr(face_detail_ellipsis));
    }
    return core_buf_str(&buffer);
}

static core_str_t face_detail_name_raw(const face_detail_ask *ask, const rows_data *data, char digits[ROWS_DIGITS_BYTES]) {
    if (ask->headline == NULL || ask->table == NULL || data->table == NULL || data->tail == NULL) {
        return (core_str_t){NULL, 0};
    }
    core_str_t name = core_str_from_cstr(ask->headline);
    const rows_field *field = rows_table_column(ask->table, ask->table->shape, name);
    if (field == NULL || field->kind != ROWS_COLUMN_WORDS) return (core_str_t){NULL, 0};
    if (face_list_class_left_out(ask->classes_left_out, field->class)) return (core_str_t){NULL, 0};
    rows_place place = {0};
    if (!rows_data_next(data, &place)) return (core_str_t){NULL, 0};
    return rows_data_text(data, place, name, digits);
}

static bool face_detail_name_write(core_str_t cleaned, core_buf_t *out) {
    size_t before = core_buf_len(out);
    core_buf_put_str(out, cleaned);
    if (core_buf_overflow(out)) {
        core_buf_truncate(out, before);
        return false;
    }
    return true;
}

bool face_detail_name(const face_detail_ask *ask, const rows_data *data, core_buf_t *out) {
    if (ask == NULL || data == NULL || out == NULL || core_buf_overflow(out)) {
        return false;
    }
    char digits[ROWS_DIGITS_BYTES];
    core_str_t raw = face_detail_name_raw(ask, data, digits);
    if (raw.ptr == NULL || raw.len == 0) {
        return false;
    }
    char room[FACE_DETAIL_NAME_BYTES + 1];
    core_str_t cleaned = face_detail_name_clean(raw, room);
    if (cleaned.len == 0) {
        return false;
    }
    return face_detail_name_write(cleaned, out);
}
