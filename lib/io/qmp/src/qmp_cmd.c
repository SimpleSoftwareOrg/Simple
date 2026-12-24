#include <string.h>

#include "lib/io/qmp/qmp_io.h"

static qmp_codec_rc qmp_cmd_append_id(core_buf_t *out, qmp_codec_rc status, uint64_t cmd_id) {
    if (status != QMP_CODEC_OK) {
        return status;
    }
    core_str_t encoded = core_buf_str(out);
    if (encoded.len < 2u || encoded.ptr[encoded.len - 2u] != '}' || encoded.ptr[encoded.len - 1u] != '\n') {
        return QMP_CODEC_INVALID;
    }
    core_buf_truncate(out, encoded.len - 2u);
    core_buf_put_str(out, core_str_from_cstr(",\"id\":"));
    core_buf_put_u64(out, cmd_id);
    core_buf_put_str(out, core_str_from_cstr("}\n"));
    return core_buf_overflow(out) ? QMP_CODEC_OVERFLOW : QMP_CODEC_OK;
}

qmp_codec_rc qmp_cmd_capabilities(core_buf_t *out, uint64_t cmd_id) {
    return qmp_cmd_append_id(out, qmp_encode_capabilities(out), cmd_id);
}

qmp_codec_rc qmp_cmd_abs_move(core_buf_t *out, uint64_t cmd_id, uint16_t pos_x, uint16_t pos_y) {
    return qmp_cmd_append_id(out, qmp_encode_abs_move(out, pos_x, pos_y), cmd_id);
}

qmp_codec_rc qmp_cmd_button(core_buf_t *out, uint64_t cmd_id, qmp_button button, bool down) {
    return qmp_cmd_append_id(out, qmp_encode_button(out, button, down), cmd_id);
}

qmp_codec_rc qmp_cmd_key(core_buf_t *out, uint64_t cmd_id, core_str_t qcode, bool down) {
    return qmp_cmd_append_id(out, qmp_encode_key(out, qcode, down), cmd_id);
}

qmp_codec_rc qmp_cmd_ups(core_buf_t *out, uint64_t cmd_id, const core_str_t *keys, size_t key_count,
                         const qmp_button *buttons, size_t button_count) {
    return qmp_cmd_append_id(out, qmp_encode_ups(out, keys, key_count, buttons, button_count), cmd_id);
}

qmp_codec_rc qmp_cmd_screendump(core_buf_t *out, uint64_t cmd_id, core_str_t filename) {
    return qmp_cmd_append_id(out, qmp_encode_screendump(out, filename), cmd_id);
}

static bool qmp_cmd_strict_u64(core_str_t text, uint64_t *value) {
    uint64_t acc = 0u;
    if (text.ptr == NULL || text.len == 0u || (text.len > 1u && text.ptr[0] == '0'))
        return false;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        if (byte < '0' || byte > '9')
            return false;
        uint64_t digit = (uint64_t)(byte - '0');
        if (acc > (UINT64_MAX - digit) / 10u)
            return false;
        acc = acc * 10u + digit;
    }
    *value = acc;
    return true;
}

static core_str_t qmp_cmd_trim_line(core_str_t line) {
    size_t len = line.len;
    if (len > 0u && line.ptr[len - 1u] == '\n') {
        len--;
    }
    if (len > 0u && line.ptr[len - 1u] == '\r') {
        len--;
    }
    return (core_str_t){line.ptr, len};
}

static bool qmp_cmd_is_open(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool qmp_cmd_is_close(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool qmp_cmd_is_bad_tok(jpull_kind_t kind) {
    return kind == JP_ERROR || kind == JP_NEED_MORE || kind == JP_END;
}

static bool qmp_cmd_skip_value(jpull_t *pull, jpull_kind_t first) {
    jpull_tok_t tok;
    uint32_t depth = qmp_cmd_is_open(first) ? 1u : 0u;
    if (qmp_cmd_is_bad_tok(first) || first == JP_KEY)
        return false;
    while (depth > 0u) {
        jpull_kind_t kind = jpull_next(pull, &tok);
        if (qmp_cmd_is_bad_tok(kind))
            return false;
        depth += qmp_cmd_is_open(kind) ? 1u : 0u;
        depth -= qmp_cmd_is_close(kind) ? 1u : 0u;
    }
    return true;
}

static bool qmp_cmd_read_id(jpull_t *pull, qmp_msg_id *out_id) {
    jpull_tok_t tok;
    uint64_t parsed = 0u;
    if (out_id->present) {
        return false;
    }
    jpull_kind_t kind = jpull_next(pull, &tok);
    if (kind != JP_NUMBER || tok.overlong || !qmp_cmd_strict_u64(tok.text, &parsed)) {
        return false;
    }
    out_id->value = parsed;
    out_id->present = true;
    return true;
}

static bool qmp_cmd_scan_id(jpull_t *pull, qmp_msg_id *out_id) {
    jpull_tok_t tok;
    if (jpull_next(pull, &tok) != JP_BEGIN_OBJ) {
        return false;
    }
    for (;;) {
        jpull_kind_t kind = jpull_next(pull, &tok);
        if (kind == JP_END_OBJ) {
            return jpull_next(pull, &tok) == JP_END;
        }
        if (kind != JP_KEY) {
            return false;
        }
        bool is_id = !tok.overlong && core_str_eq(tok.text, core_str_from_cstr("id"));
        bool step_ok = is_id ? qmp_cmd_read_id(pull, out_id) : qmp_cmd_skip_value(pull, jpull_next(pull, &tok));
        if (!step_ok) {
            return false;
        }
    }
}

static bool qmp_cmd_start_pull(qmp_codec_scratch *scratch, core_str_t trimmed) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = QMP_JSON_DEPTH;
    limits.skip_overlong = true;
    if (!jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits)) {
        return false;
    }
    return jpull_feed(&scratch->pull, trimmed, true);
}

qmp_codec_rc qmp_parse_line_id(qmp_codec_scratch *scratch, core_str_t line, qmp_message *out_msg, qmp_msg_id *out_id) {
    if (scratch == NULL || out_msg == NULL || out_id == NULL || (line.ptr == NULL && line.len > 0u)) {
        return QMP_CODEC_ARG;
    }
    out_id->value = 0u;
    out_id->present = false;
    qmp_codec_rc status = qmp_parse_line(scratch, line, out_msg);
    if (status != QMP_CODEC_OK) {
        return status;
    }
    core_str_t trimmed = qmp_cmd_trim_line(line);
    if (!qmp_cmd_start_pull(scratch, trimmed) || !qmp_cmd_scan_id(&scratch->pull, out_id)) {
        memset(out_msg, 0, sizeof *out_msg);
        out_id->value = 0u;
        out_id->present = false;
        return QMP_CODEC_INVALID;
    }
    return QMP_CODEC_OK;
}

qmp_io_rc qmp_port_recv_msg_id(qmp_port port, qmp_msg_buf work, qmp_message *out_msg, qmp_msg_id *out_id) {
    size_t line_len = 0u;
    if (port.ops == NULL || port.ops->recv_line == NULL || work.line_buf == NULL ||
        work.line_cap == 0u || work.scratch == NULL || out_msg == NULL || out_id == NULL) {
        return QMP_IO_ARG;
    }
    memset(out_msg, 0, sizeof *out_msg);
    out_id->value = 0u;
    out_id->present = false;
    qmp_io_rc status = port.ops->recv_line(port.context, work.line_buf, work.line_cap, &line_len);
    if (status != QMP_IO_OK) {
        return status;
    }
    if (qmp_parse_line_id(work.scratch, (core_str_t){work.line_buf, line_len}, out_msg, out_id) != QMP_CODEC_OK) {
        return QMP_IO_BAD_MSG;
    }
    return QMP_IO_OK;
}
