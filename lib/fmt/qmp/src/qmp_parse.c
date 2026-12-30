#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/qmp/src/qmp_internal.h"

enum { UTF8_CONT_MASK = 0xC0u, UTF8_CONT_TAG = 0x80u, TOP_KEY_COUNT = 5, QMP_TOP_NONE = 0 };

enum {
    TOP_FLAG_GREETING = 1u << 0,
    TOP_FLAG_RETURN = 1u << 1,
    TOP_FLAG_ERROR = 1u << 2,
    TOP_FLAG_EVENT = 1u << 3,
    TOP_FLAG_STAMP = 1u << 4,
    TOP_MSG_MASK = TOP_FLAG_GREETING | TOP_FLAG_RETURN | TOP_FLAG_ERROR | TOP_FLAG_EVENT
};

static qmp_codec_rc map_jpull_err(jpull_err_t err) {
    if (err == JPULL_E_UTF8) {
        return QMP_CODEC_UTF8;
    }
    if (err == JPULL_E_DEPTH) {
        return QMP_CODEC_DEPTH;
    }
    return QMP_CODEC_INVALID;
}

jpull_kind_t qmp_next(qmp_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->scratch->pull, &reader->token);
    if (kind == JP_ERROR) {
        reader->status = map_jpull_err(reader->token.err);
        return JP_ERROR;
    }
    if (kind == JP_NEED_MORE) {
        reader->status = QMP_CODEC_INVALID;
        return JP_ERROR;
    }
    return kind;
}

static bool is_open(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool is_close(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool is_value_start(jpull_kind_t kind) {
    return kind != JP_ERROR && kind != JP_END && kind != JP_KEY && !is_close(kind);
}

bool qmp_skip_value(qmp_reader *reader, jpull_kind_t first) {
    uint32_t depth = is_open(first) ? 1u : 0u;
    if (!is_value_start(first)) {
        return false;
    }
    while (depth > 0u) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_ERROR || kind == JP_END) {
            return false;
        }
        depth += is_open(kind) ? 1u : 0u;
        depth -= is_close(kind) ? 1u : 0u;
    }
    return true;
}

static uint32_t utf8_prefix_len(const char *src, uint32_t limit) {
    uint32_t count = limit;
    while (count > 0u && (((unsigned char)src[count] & UTF8_CONT_MASK) == UTF8_CONT_TAG)) {
        count--;
    }
    return count;
}

static uint32_t bounded_len(size_t raw_len, uint32_t max_len, bool *truncated) {
    uint32_t count = 0u;
    *truncated = raw_len > max_len;
    while (count < max_len && count < raw_len) {
        count++;
    }
    return count;
}

bool qmp_copy_bounded(const jpull_tok_t *token, qmp_bounded_text target) {
    uint32_t max_len = target.cap - 1u;
    if (token->overlong) {
        *target.length = 0u;
        *target.truncated = true;
        target.dest[0] = '\0';
        return true;
    }
    uint32_t copy_len = bounded_len(token->text.len, max_len, target.truncated);
    copy_len = *target.truncated ? utf8_prefix_len(token->text.ptr, max_len) : copy_len;
    if (copy_len > 0u) {
        memcpy(target.dest, token->text.ptr, copy_len);
    }
    target.dest[copy_len] = '\0';
    *target.length = copy_len;
    return true;
}

bool qmp_read_u32(qmp_reader *reader, jpull_kind_t kind, uint32_t limit, uint32_t *value) {
    core_str_t text = reader->token.text;
    uint32_t acc = 0u;
    if (kind != JP_NUMBER || reader->token.overlong || text.len == 0u) {
        return false;
    }
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        if (byte < '0' || byte > '9') {
            return false;
        }
        uint32_t digit = (uint32_t)(byte - '0');
        if (digit > limit || acc > (limit - digit) / CORE_DECIMAL_BASE) {
            return false;
        }
        acc = acc * CORE_DECIMAL_BASE + digit;
    }
    *value = acc;
    return true;
}

static bool apply_signed_mag(bool neg, uint64_t mag, int64_t *value) {
    if (neg) {
        if (mag > (uint64_t)INT64_MAX + 1u) {
            return false;
        }
        *value = (int64_t)(0u - mag);
        return true;
    }
    if (mag > (uint64_t)INT64_MAX) {
        return false;
    }
    *value = (int64_t)mag;
    return true;
}

bool qmp_read_i64(qmp_reader *reader, jpull_kind_t kind, int64_t *value) {
    core_str_t text = reader->token.text;
    bool neg = false;
    uint64_t mag = 0u;
    if (kind != JP_NUMBER || reader->token.overlong || text.len == 0u) {
        return false;
    }
    if (text.ptr[0] == '-') {
        neg = true;
        text.ptr++;
        text.len--;
    }
    if (!core_parse_u64(text, &mag)) {
        return false;
    }
    return apply_signed_mag(neg, mag, value);
}

static core_str_t trim_line(core_str_t line, bool *valid) {
    size_t len = line.len;
    if (len > 0u && line.ptr[len - 1u] == '\n') {
        len--;
    }
    if (len > 0u && line.ptr[len - 1u] == '\r') {
        len--;
    }
    *valid = len > 0u;
    for (size_t idx = 0u; idx < len; idx++) {
        if (line.ptr[idx] == '\n' || line.ptr[idx] == '\r') {
            *valid = false;
            break;
        }
    }
    return (core_str_t){line.ptr, len};
}

static uint32_t top_key_flag(const jpull_tok_t *token) {
    static const char *const names[TOP_KEY_COUNT] = {"QMP", "return", "error", "event", "timestamp"};
    static const uint32_t flags[TOP_KEY_COUNT] = {
        TOP_FLAG_GREETING, TOP_FLAG_RETURN, TOP_FLAG_ERROR, TOP_FLAG_EVENT, TOP_FLAG_STAMP};
    if (token->overlong) {
        return QMP_TOP_NONE;
    }
    for (size_t idx = 0u; idx < TOP_KEY_COUNT; idx++) {
        if (core_str_eq(token->text, core_str_from_cstr(names[idx]))) {
            return flags[idx];
        }
    }
    return QMP_TOP_NONE;
}

static bool handle_event_name(qmp_reader *reader, jpull_kind_t val, qmp_event_info *event) {
    qmp_bounded_text target = {event->name, QMP_EVENT_CAP, &event->name_len, &event->name_truncated};
    if (val != JP_STRING) {
        return false;
    }
    if (!reader->token.overlong && reader->token.text.len == 0u) {
        return false;
    }
    return qmp_copy_bounded(&reader->token, target);
}

static bool handle_msg_value(qmp_reader *reader, uint32_t flag, jpull_kind_t val, qmp_message *out) {
    if (flag == TOP_FLAG_GREETING) {
        out->kind = QMP_MSG_GREETING;
        return val == JP_BEGIN_OBJ && qmp_parse_greeting_obj(reader, &out->version);
    }
    if (flag == TOP_FLAG_ERROR) {
        out->kind = QMP_MSG_ERROR;
        return val == JP_BEGIN_OBJ && qmp_parse_error_obj(reader, &out->error);
    }
    if (flag == TOP_FLAG_EVENT) {
        out->kind = QMP_MSG_EVENT;
        return handle_event_name(reader, val, &out->event);
    }
    out->kind = QMP_MSG_RETURN;
    return qmp_skip_value(reader, val);
}

static bool handle_top_value(qmp_reader *reader, uint32_t flag, jpull_kind_t val, qmp_message *out) {
    if ((flag & TOP_MSG_MASK) != 0u) {
        return handle_msg_value(reader, flag, val, out);
    }
    if (flag == TOP_FLAG_STAMP) {
        return val == JP_BEGIN_OBJ && qmp_parse_timestamp_obj(reader, &out->event.stamp);
    }
    return qmp_skip_value(reader, val);
}

static bool flag_allowed(uint32_t seen, uint32_t flag) {
    if ((seen & flag) != 0u) {
        return false;
    }
    if ((flag & TOP_MSG_MASK) != 0u && (seen & TOP_MSG_MASK) != 0u) {
        return false;
    }
    return true;
}

static bool parse_top_members(qmp_reader *reader, qmp_message *out) {
    uint32_t seen = 0u;
    for (;;) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_END_OBJ) {
            return (seen & TOP_MSG_MASK) != 0u;
        }
        if (kind != JP_KEY) {
            return false;
        }
        uint32_t flag = top_key_flag(&reader->token);
        if (!flag_allowed(seen, flag)) {
            return false;
        }
        seen |= flag;
        if (!handle_top_value(reader, flag, qmp_next(reader), out)) {
            return false;
        }
    }
}

static bool start_pull(qmp_codec_scratch *scratch, core_str_t trimmed) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = QMP_JSON_DEPTH;
    limits.skip_overlong = true;
    if (!jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits)) {
        return false;
    }
    return jpull_feed(&scratch->pull, trimmed, true);
}

static bool parse_args_bad(const qmp_codec_scratch *scratch, core_str_t line, const qmp_message *out) {
    return scratch == NULL || out == NULL || (line.ptr == NULL && line.len > 0u);
}

static bool parse_document(qmp_reader *reader, qmp_message *out) {
    if (qmp_next(reader) != JP_BEGIN_OBJ) {
        return false;
    }
    if (!parse_top_members(reader, out)) {
        return false;
    }
    return qmp_next(reader) == JP_END;
}

qmp_codec_rc qmp_parse_line(qmp_codec_scratch *scratch, core_str_t line, qmp_message *out) {
    bool valid = false;
    if (parse_args_bad(scratch, line, out)) {
        return QMP_CODEC_ARG;
    }
    memset(out, 0, sizeof *out);
    core_str_t trimmed = trim_line(line, &valid);
    if (!valid || !start_pull(scratch, trimmed)) {
        return QMP_CODEC_INVALID;
    }
    qmp_reader reader = {scratch, {JP_ERROR, {NULL, 0u}, 0u, JPULL_OK, false}, QMP_CODEC_INVALID};
    if (!parse_document(&reader, out)) {
        memset(out, 0, sizeof *out);
        return reader.status;
    }
    if (out->kind != QMP_MSG_EVENT) {
        memset(&out->event, 0, sizeof out->event);
    }
    return QMP_CODEC_OK;
}
