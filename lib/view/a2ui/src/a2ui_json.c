#include <string.h>

#include "lib/view/a2ui/src/a2ui_priv.h"

a2ui_view_rc_t a2ui_view_map_wire_rc(a2ui_out_rc_t wire_rc) {
    switch (wire_rc) {
    case A2UI_OUT_OK:
        return A2UI_VIEW_OK;
    case A2UI_OUT_OVERFLOW:
        return A2UI_VIEW_OVERFLOW;
    case A2UI_OUT_BAD_UTF8:
        return A2UI_VIEW_BAD_UTF8;
    case A2UI_OUT_BAD_JSON:
        return A2UI_VIEW_BAD_JSON;
    case A2UI_OUT_DEPTH:
        return A2UI_VIEW_DEPTH;
    case A2UI_OUT_BAD_ARG:
    default:
        return A2UI_VIEW_BAD_ARG;
    }
}

static a2ui_view_rc_t map_pull_err(jpull_err_t err) {
    if (err == JPULL_E_UTF8) {
        return A2UI_VIEW_BAD_UTF8;
    }
    if (err == JPULL_E_DEPTH) {
        return A2UI_VIEW_DEPTH;
    }
    if (err == JPULL_E_NOMEM || err == JPULL_E_LIMIT) {
        return A2UI_VIEW_OVERFLOW;
    }
    return A2UI_VIEW_BAD_JSON;
}

static bool write_container_token(json_writer_t *writer, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) {
        json_w_begin_object(writer);
    } else if (kind == JP_END_OBJ) {
        json_w_end_object(writer);
    } else if (kind == JP_BEGIN_ARR) {
        json_w_begin_array(writer);
    } else if (kind == JP_END_ARR) {
        json_w_end_array(writer);
    } else {
        return false;
    }
    return true;
}

static bool write_scalar_token(json_writer_t *writer, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        json_w_key(writer, tok->text);
    } else if (tok->kind == JP_STRING) {
        json_w_string(writer, tok->text);
    } else if (tok->kind == JP_NUMBER) {
        json_w_number_text(writer, tok->text);
    } else if (tok->kind == JP_TRUE || tok->kind == JP_FALSE) {
        json_w_bool(writer, tok->kind == JP_TRUE);
    } else if (tok->kind == JP_NULL) {
        json_w_null(writer);
    } else {
        return false;
    }
    return true;
}

a2ui_view_rc_t a2ui_view_write_raw_token(json_writer_t *writer, const jpull_tok_t *tok) {
    if (write_container_token(writer, tok->kind) || write_scalar_token(writer, tok)) {
        return A2UI_VIEW_OK;
    }
    return A2UI_VIEW_BAD_JSON;
}

static a2ui_view_rc_t init_scratch_writer(a2ui_view_scratch_t *scratch, core_buf_t *buf, json_writer_t *writer) {
    if (scratch == NULL || !core_buf_init(buf, scratch->json_room, sizeof scratch->json_room)) {
        return A2UI_VIEW_BAD_ARG;
    }
    return json_w_init(writer, buf) ? A2UI_VIEW_OK : A2UI_VIEW_BAD_ARG;
}

static a2ui_view_rc_t replay_one_token(jpull_t *pull, json_writer_t *writer, bool *done) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(pull, &tok);
    if (kind == JP_END) {
        *done = true;
        return json_w_ok(writer) ? A2UI_VIEW_OK : A2UI_VIEW_OVERFLOW;
    }
    if (kind == JP_ERROR) {
        return map_pull_err(tok.err);
    }
    if (a2ui_view_write_raw_token(writer, &tok) != A2UI_VIEW_OK) {
        return A2UI_VIEW_BAD_JSON;
    }
    return json_w_ok(writer) ? A2UI_VIEW_OK : A2UI_VIEW_OVERFLOW;
}

a2ui_view_rc_t a2ui_view_replay_json(a2ui_view_scratch_t *scratch, json_writer_t *writer, core_str_t json_in) {
    jpull_limits_t limits = {A2UI_VIEW_MAX_DEPTH, SIZE_MAX, false};
    if (!jpull_init(&scratch->pull, scratch->wire.room, sizeof scratch->wire.room, &limits) ||
        !jpull_feed(&scratch->pull, json_in, true)) {
        return A2UI_VIEW_BAD_ARG;
    }
    bool done = false;
    while (!done) {
        a2ui_view_rc_t step_rc = replay_one_token(&scratch->pull, writer, &done);
        if (step_rc != A2UI_VIEW_OK) {
            return step_rc;
        }
    }
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_compact_json(a2ui_view_scratch_t *scratch, core_str_t json_in, core_str_t *json_out) {
    core_buf_t buf;
    json_writer_t writer;
    if (json_out == NULL || (json_in.ptr == NULL && json_in.len > 0u) ||
        init_scratch_writer(scratch, &buf, &writer) != A2UI_VIEW_OK) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t replay_rc = a2ui_view_replay_json(scratch, &writer, json_in);
    if (replay_rc != A2UI_VIEW_OK) {
        return replay_rc;
    }
    if (!json_w_done(&writer)) {
        return core_buf_overflow(&buf) ? A2UI_VIEW_OVERFLOW : A2UI_VIEW_BAD_JSON;
    }
    *json_out = core_buf_str(&buf);
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_encode_str_json(a2ui_view_scratch_t *scratch, core_str_t text, core_str_t *json_out) {
    core_buf_t buf;
    json_writer_t writer;
    if (json_out == NULL || (text.ptr == NULL && text.len > 0u) ||
        init_scratch_writer(scratch, &buf, &writer) != A2UI_VIEW_OK) {
        return A2UI_VIEW_BAD_ARG;
    }
    json_w_string(&writer, text);
    if (!json_w_done(&writer)) {
        return core_buf_overflow(&buf) ? A2UI_VIEW_OVERFLOW : A2UI_VIEW_BAD_UTF8;
    }
    *json_out = core_buf_str(&buf);
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_encode_children_json(
    a2ui_view_scratch_t *scratch,
    const core_str_t *child_ids,
    size_t child_count,
    core_str_t *json_out) {
    core_buf_t buf;
    json_writer_t writer;
    if (json_out == NULL || (child_ids == NULL && child_count > 0u) ||
        init_scratch_writer(scratch, &buf, &writer) != A2UI_VIEW_OK) {
        return A2UI_VIEW_BAD_ARG;
    }
    json_w_begin_array(&writer);
    for (size_t index = 0u; index < child_count; index++) {
        json_w_string(&writer, child_ids[index]);
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer)) {
        return core_buf_overflow(&buf) ? A2UI_VIEW_OVERFLOW : A2UI_VIEW_BAD_UTF8;
    }
    *json_out = core_buf_str(&buf);
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_encode_i64_json(a2ui_view_scratch_t *scratch, int64_t value, core_str_t *json_out) {
    core_buf_t buf;
    json_writer_t writer;
    if (json_out == NULL || init_scratch_writer(scratch, &buf, &writer) != A2UI_VIEW_OK) {
        return A2UI_VIEW_BAD_ARG;
    }
    json_w_i64(&writer, value);
    if (!json_w_done(&writer)) {
        return A2UI_VIEW_OVERFLOW;
    }
    *json_out = core_buf_str(&buf);
    return A2UI_VIEW_OK;
}

bool a2ui_view_valid_pointer(core_str_t path) {
    if (path.ptr == NULL || path.len < 2u || path.ptr[0] != '/') {
        return false;
    }
    for (size_t index = 1u; index < path.len; index++) {
        if (path.ptr[index] != '~') {
            continue;
        }
        if (index + 1u >= path.len) {
            return false;
        }
        char next_byte = path.ptr[index + 1u];
        if (next_byte != '0' && next_byte != '1') {
            return false;
        }
        index++;
    }
    return true;
}

static bool seg_is_all_digits(core_str_t seg) {
    if (seg.len == 0u) {
        return false;
    }
    for (size_t index = 0u; index < seg.len; index++) {
        unsigned char byte_val = (unsigned char)seg.ptr[index];
        if (byte_val < (unsigned char)'0' || byte_val > (unsigned char)'9') {
            return false;
        }
    }
    return true;
}

static bool seg_is_valid_index(core_str_t seg) {
    if (seg.len == 0u || seg.len > 9u || (seg.len > 1u && seg.ptr[0] == '0')) {
        return false;
    }
    uint64_t parsed = 0u;
    for (size_t index = 0u; index < seg.len; index++) {
        unsigned char digit = (unsigned char)seg.ptr[index];
        parsed = parsed * 10u + (uint64_t)(digit - (unsigned char)'0');
    }
    return parsed <= 4095u;
}

static bool seg_is_forbidden(core_str_t seg) {
    return core_str_eq(seg, core_str_from_cstr("__proto__")) ||
           core_str_eq(seg, core_str_from_cstr("constructor")) ||
           core_str_eq(seg, core_str_from_cstr("prototype"));
}

static bool next_raw_segment(core_str_t path, size_t *cursor, core_str_t *out_seg) {
    size_t start = *cursor;
    size_t pos = start;
    while (pos < path.len && path.ptr[pos] != '/') {
        pos++;
    }
    out_seg->ptr = path.ptr + start;
    out_seg->len = pos - start;
    if (pos < path.len) {
        *cursor = pos + 1u;
        return true;
    }
    *cursor = path.len;
    return false;
}

a2ui_view_rc_t a2ui_view_check_pointer_rules(core_str_t path) {
    if (!a2ui_view_valid_pointer(path)) {
        return A2UI_VIEW_BAD_ARG;
    }
    size_t cursor = 1u;
    for (;;) {
        core_str_t seg;
        bool has_more = next_raw_segment(path, &cursor, &seg);
        if (seg.len == 0u || seg_is_forbidden(seg)) {
            return A2UI_VIEW_BAD_PATH;
        }
        if (seg_is_all_digits(seg) && !seg_is_valid_index(seg)) {
            return A2UI_VIEW_BAD_PATH;
        }
        if (!has_more) {
            return A2UI_VIEW_OK;
        }
    }
}

bool a2ui_view_paths_mix_container(core_str_t left_path, core_str_t right_path) {
    size_t left_cursor = 1u;
    size_t right_cursor = 1u;
    size_t seg_depth = 0u;
    for (;;) {
        core_str_t left_seg;
        core_str_t right_seg;
        bool left_more = next_raw_segment(left_path, &left_cursor, &left_seg);
        bool right_more = next_raw_segment(right_path, &right_cursor, &right_seg);
        if (!core_str_eq(left_seg, right_seg)) {
            return seg_depth > 0u && seg_is_all_digits(left_seg) != seg_is_all_digits(right_seg);
        }
        if (!left_more || !right_more) {
            return false;
        }
        seg_depth++;
    }
}

core_str_t a2ui_view_top_key_path(core_str_t path) {
    for (size_t index = 1u; index < path.len; index++) {
        if (path.ptr[index] == '/') {
            return (core_str_t){path.ptr, index};
        }
    }
    return path;
}

bool a2ui_view_pointer_is_single(core_str_t path) {
    if (!a2ui_view_valid_pointer(path)) {
        return false;
    }
    for (size_t index = 1u; index < path.len; index++) {
        if (path.ptr[index] == '/') {
            return false;
        }
    }
    return true;
}

bool a2ui_view_unescape_segment(core_str_t path, char *out_buf, size_t out_cap, core_str_t *out_key) {
    size_t write_pos = 0u;
    for (size_t index = 1u; index < path.len; index++) {
        char byte_val = path.ptr[index];
        if (byte_val == '~') {
            index++;
            byte_val = (path.ptr[index] == '1') ? '/' : '~';
        }
        if (write_pos >= out_cap) {
            return false;
        }
        out_buf[write_pos] = byte_val;
        write_pos++;
    }
    out_key->ptr = out_buf;
    out_key->len = write_pos;
    return true;
}
