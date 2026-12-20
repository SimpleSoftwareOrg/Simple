#include "lib/fmt/qmp/src/qmp_internal.h"

enum {
    ERR_FLAG_CLASS = 1u << 0,
    ERR_FLAG_DESC = 1u << 1,
    ERR_FLAG_BOTH = ERR_FLAG_CLASS | ERR_FLAG_DESC,
    STAMP_FLAG_SEC = 1u << 0,
    STAMP_FLAG_USEC = 1u << 1,
    STAMP_FLAG_BOTH = STAMP_FLAG_SEC | STAMP_FLAG_USEC,
    VER_FLAG_MAJOR = 1u << 0,
    VER_FLAG_MINOR = 1u << 1,
    VER_FLAG_MICRO = 1u << 2,
    VER_FLAG_ALL = VER_FLAG_MAJOR | VER_FLAG_MINOR | VER_FLAG_MICRO
};

static bool key_is(const jpull_tok_t *token, const char *name) {
    return !token->overlong && core_str_eq(token->text, core_str_from_cstr(name));
}

static bool handle_error_field(qmp_reader *reader, uint32_t *seen, bool is_class, qmp_error_info *error) {
    uint32_t flag = is_class ? ERR_FLAG_CLASS : ERR_FLAG_DESC;
    qmp_bounded_text target = is_class
        ? (qmp_bounded_text){error->error_class, QMP_CLASS_CAP, &error->class_len, &error->class_truncated}
        : (qmp_bounded_text){error->desc, QMP_DESC_CAP, &error->desc_len, &error->desc_truncated};
    if ((*seen & flag) != 0u) {
        return false;
    }
    *seen |= flag;
    if (qmp_next(reader) != JP_STRING) {
        return false;
    }
    return qmp_copy_bounded(&reader->token, target);
}

static bool parse_error_member(qmp_reader *reader, uint32_t *seen, qmp_error_info *error) {
    if (key_is(&reader->token, "class")) {
        return handle_error_field(reader, seen, true, error);
    }
    if (key_is(&reader->token, "desc")) {
        return handle_error_field(reader, seen, false, error);
    }
    return qmp_skip_value(reader, qmp_next(reader));
}

bool qmp_parse_error_obj(qmp_reader *reader, qmp_error_info *error) {
    uint32_t seen = 0u;
    for (;;) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_END_OBJ) {
            return (seen & ERR_FLAG_BOTH) == ERR_FLAG_BOTH;
        }
        if (kind != JP_KEY || !parse_error_member(reader, &seen, error)) {
            return false;
        }
    }
}

static bool handle_stamp_field(qmp_reader *reader, uint32_t *seen, bool is_sec, qmp_timestamp *stamp) {
    uint32_t flag = is_sec ? STAMP_FLAG_SEC : STAMP_FLAG_USEC;
    if ((*seen & flag) != 0u) {
        return false;
    }
    *seen |= flag;
    jpull_kind_t val = qmp_next(reader);
    if (is_sec) {
        return qmp_read_i64(reader, val, &stamp->seconds);
    }
    return qmp_read_u32(reader, val, QMP_MICROSEC_MAX, &stamp->microseconds);
}

static bool parse_stamp_member(qmp_reader *reader, uint32_t *seen, qmp_timestamp *stamp) {
    if (key_is(&reader->token, "seconds")) {
        return handle_stamp_field(reader, seen, true, stamp);
    }
    if (key_is(&reader->token, "microseconds")) {
        return handle_stamp_field(reader, seen, false, stamp);
    }
    return qmp_skip_value(reader, qmp_next(reader));
}

bool qmp_parse_timestamp_obj(qmp_reader *reader, qmp_timestamp *stamp) {
    uint32_t seen = 0u;
    for (;;) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_END_OBJ) {
            stamp->present = (seen & STAMP_FLAG_BOTH) == STAMP_FLAG_BOTH;
            return stamp->present;
        }
        if (kind != JP_KEY || !parse_stamp_member(reader, &seen, stamp)) {
            return false;
        }
    }
}

static bool handle_ver_field(qmp_reader *reader, uint32_t *seen, uint32_t flag, uint32_t *dest) {
    if ((*seen & flag) != 0u) {
        return false;
    }
    *seen |= flag;
    return qmp_read_u32(reader, qmp_next(reader), UINT32_MAX, dest);
}

static bool parse_ver_member(qmp_reader *reader, uint32_t *seen, qmp_version *version) {
    if (key_is(&reader->token, "major")) {
        return handle_ver_field(reader, seen, VER_FLAG_MAJOR, &version->major);
    }
    if (key_is(&reader->token, "minor")) {
        return handle_ver_field(reader, seen, VER_FLAG_MINOR, &version->minor);
    }
    if (key_is(&reader->token, "micro")) {
        return handle_ver_field(reader, seen, VER_FLAG_MICRO, &version->micro);
    }
    return qmp_skip_value(reader, qmp_next(reader));
}

static bool parse_qemu_version_obj(qmp_reader *reader, qmp_version *version) {
    uint32_t seen = 0u;
    for (;;) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_END_OBJ) {
            version->present = (seen & VER_FLAG_ALL) == VER_FLAG_ALL;
            return true;
        }
        if (kind != JP_KEY || !parse_ver_member(reader, &seen, version)) {
            return false;
        }
    }
}

static bool parse_version_outer(qmp_reader *reader, qmp_version *version) {
    for (;;) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_END_OBJ) {
            return true;
        }
        if (kind != JP_KEY) {
            return false;
        }
        if (key_is(&reader->token, "qemu")) {
            if (qmp_next(reader) != JP_BEGIN_OBJ || !parse_qemu_version_obj(reader, version)) {
                return false;
            }
        } else if (!qmp_skip_value(reader, qmp_next(reader))) {
            return false;
        }
    }
}

bool qmp_parse_greeting_obj(qmp_reader *reader, qmp_version *version) {
    for (;;) {
        jpull_kind_t kind = qmp_next(reader);
        if (kind == JP_END_OBJ) {
            return true;
        }
        if (kind != JP_KEY) {
            return false;
        }
        if (key_is(&reader->token, "version")) {
            if (qmp_next(reader) != JP_BEGIN_OBJ || !parse_version_outer(reader, version)) {
                return false;
            }
        } else if (!qmp_skip_value(reader, qmp_next(reader))) {
            return false;
        }
    }
}
