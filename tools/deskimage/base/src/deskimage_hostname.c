#include "tools/deskimage/base/deskimage_base.h"

typedef struct deskimage_host_place {
    const char *path;
    uint32_t line;
} deskimage_host_place;

static bool deskimage_hostname_fail_text(deskimage_error *error, const char *path, uint32_t line,
                                         const char *text) {
    if (path != NULL) {
        return deskimage_error_text_line(error, path, line, text);
    }
    return deskimage_error_bare_text(error, text);
}

static bool deskimage_hostname_fail_token(deskimage_error *error, core_str_t candidate, const char *prefix,
                                          const deskimage_host_place *place) {
    core_buf_t buf;
    if (place->path != NULL) {
        deskimage_error_start_line(error, &buf, place->path, place->line);
    } else {
        deskimage_error_start_bare(error, &buf);
    }
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    deskimage_put_repr(&buf, candidate);
    return false;
}

static bool deskimage_hostname_ascii_ok(core_str_t candidate) {
    for (size_t index = 0; index < candidate.len; index++) {
        unsigned char byte = (unsigned char)candidate.ptr[index];
        if (byte == '\n' || byte == '\r' || byte >= 0x80u) {
            return false;
        }
    }
    return true;
}

static bool deskimage_hostname_label_chars(core_str_t label) {
    if (label.len == 0u || label.len > DESKIMAGE_MAX_LABEL_BYTES) {
        return false;
    }
    for (size_t index = 0; index < label.len; index++) {
        unsigned char byte = (unsigned char)label.ptr[index];
        bool allowed = (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-';
        if (!allowed) {
            return false;
        }
    }
    return label.ptr[0] != '-' && label.ptr[label.len - 1u] != '-';
}

static bool deskimage_hostname_label_numeric(core_str_t label) {
    if (label.len == 0u) {
        return false;
    }
    for (size_t index = 0; index < label.len; index++) {
        unsigned char byte = (unsigned char)label.ptr[index];
        if (byte < '0' || byte > '9') {
            return false;
        }
    }
    return true;
}

static bool deskimage_hostname_label_numeric_or_hex(core_str_t label) {
    if (deskimage_hostname_label_numeric(label)) {
        return true;
    }
    if (label.len < 3u || label.ptr[0] != '0' || label.ptr[1] != 'x') {
        return false;
    }
    for (size_t index = 2; index < label.len; index++) {
        unsigned char byte = (unsigned char)label.ptr[index];
        bool allowed = (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
        if (!allowed) {
            return false;
        }
    }
    return true;
}

static bool deskimage_hostname_all_labels_valid(deskimage_error *error, core_str_t candidate,
                                                const deskimage_host_place *place) {
    size_t start = 0;
    for (size_t position = 0; position <= candidate.len; position++) {
        bool end = position == candidate.len || candidate.ptr[position] == '.';
        if (!end) {
            continue;
        }
        core_str_t label = {candidate.ptr + start, position - start};
        if (!deskimage_hostname_label_chars(label)) {
            return deskimage_hostname_fail_token(error, candidate, "invalid hostname label: ", place);
        }
        start = position + 1u;
    }
    return true;
}

static core_str_t deskimage_hostname_last_label(core_str_t candidate) {
    size_t start = 0;
    for (size_t position = 0; position < candidate.len; position++) {
        if (candidate.ptr[position] == '.') {
            start = position + 1u;
        }
    }
    return (core_str_t){candidate.ptr + start, candidate.len - start};
}

static bool deskimage_hostname_all_numeric_or_hex(core_str_t candidate) {
    size_t start = 0;
    for (size_t position = 0; position <= candidate.len; position++) {
        bool end = position == candidate.len || candidate.ptr[position] == '.';
        if (!end) {
            continue;
        }
        core_str_t label = {candidate.ptr + start, position - start};
        if (!deskimage_hostname_label_numeric_or_hex(label)) {
            return false;
        }
        start = position + 1u;
    }
    return true;
}

static bool deskimage_hostname_has_dot(core_str_t candidate) {
    for (size_t index = 0; index < candidate.len; index++) {
        if (candidate.ptr[index] == '.') {
            return true;
        }
    }
    return false;
}

static bool deskimage_hostname_check_literal(deskimage_error *error, core_str_t candidate,
                                             const deskimage_host_place *place) {
    core_str_t last = deskimage_hostname_last_label(candidate);
    if (deskimage_hostname_label_numeric(last) || deskimage_hostname_all_numeric_or_hex(candidate)) {
        return deskimage_hostname_fail_token(error, candidate, "address literal is not allowed: ", place);
    }
    return true;
}

bool deskimage_hostname_check(deskimage_error *error, core_str_t candidate, const char *path, uint32_t line) {
    deskimage_host_place place = {path, line};
    if (candidate.len == 0u || candidate.ptr == NULL) {
        return deskimage_hostname_fail_text(error, path, line, "empty hostname");
    }
    if (!deskimage_hostname_ascii_ok(candidate)) {
        return deskimage_hostname_fail_token(error, candidate, "invalid characters in hostname: ", &place);
    }
    if (candidate.len < DESKIMAGE_MIN_HOSTNAME_BYTES || candidate.len > DESKIMAGE_MAX_HOSTNAME_BYTES) {
        return deskimage_hostname_fail_text(error, path, line, "hostname length must be 4..128 bytes");
    }
    if (!deskimage_hostname_has_dot(candidate)) {
        return deskimage_hostname_fail_token(error, candidate, "hostname must contain at least one dot: ", &place);
    }
    if (!deskimage_hostname_all_labels_valid(error, candidate, &place)) {
        return false;
    }
    return deskimage_hostname_check_literal(error, candidate, &place);
}
