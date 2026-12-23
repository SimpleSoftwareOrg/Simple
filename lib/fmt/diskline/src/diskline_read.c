#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/diskline/src/diskline_rules.h"

static int dkline_lower_hex_val(uint8_t byte) {
    if (byte >= '0' && byte <= '9') {
        return (int)(byte - '0');
    }
    if (byte >= 'a' && byte <= 'f') {
        return (int)(byte - 'a') + 10;
    }
    return -1;
}

static int dkline_upper_hex_val(uint8_t byte) {
    if (byte >= '0' && byte <= '9') {
        return (int)(byte - '0');
    }
    if (byte >= 'A' && byte <= 'F') {
        return (int)(byte - 'A') + 10;
    }
    return -1;
}

static bool dkline_take_token(core_str_t *rest, core_str_t *token) {
    const char *space = memchr(rest->ptr, ' ', rest->len);
    size_t length;
    if (space == NULL) {
        return false;
    }
    length = (size_t)(space - rest->ptr);
    if (length == 0u) {
        return false;
    }
    *token = (core_str_t){rest->ptr, length};
    rest->ptr += length + 1u;
    rest->len -= length + 1u;
    return true;
}

static bool dkline_parse_u64(core_str_t token, uint64_t *out) {
    uint64_t acc = 0;
    if (token.len == 0u || (token.len > 1u && token.ptr[0] == '0')) {
        return false;
    }
    for (size_t index = 0; index < token.len; index++) {
        uint8_t byte = (uint8_t)token.ptr[index];
        uint64_t digit;
        if (byte < '0' || byte > '9') {
            return false;
        }
        digit = (uint64_t)(byte - '0');
        if (acc > (UINT64_MAX - digit) / 10u) {
            return false;
        }
        acc = acc * 10u + digit;
    }
    *out = acc;
    return true;
}

static bool dkline_take_u64(core_str_t *rest, uint64_t *out) {
    core_str_t token;
    return dkline_take_token(rest, &token) && dkline_parse_u64(token, out);
}

static bool dkline_take_u32(core_str_t *rest, uint32_t *out) {
    uint64_t value = 0;
    if (!dkline_take_u64(rest, &value) || value > UINT32_MAX) {
        return false;
    }
    *out = value & UINT32_MAX;
    return true;
}

static bool dkline_take_u8_max(core_str_t *rest, uint8_t limit, uint8_t *out) {
    uint64_t value = 0;
    if (!dkline_take_u64(rest, &value) || value > limit) {
        return false;
    }
    *out = value & UINT8_MAX;
    return true;
}

static bool dkline_take_i64_nonneg(core_str_t *rest, int64_t *out) {
    uint64_t value = 0;
    if (!dkline_take_u64(rest, &value) || value > (uint64_t)INT64_MAX) {
        return false;
    }
    *out = (int64_t)value;
    return true;
}

static bool dkline_parse_hex16(core_str_t token, uint64_t *out) {
    uint64_t acc = 0;
    if (token.len != 16u) {
        return false;
    }
    for (size_t index = 0; index < 16u; index++) {
        int nibble = dkline_lower_hex_val((uint8_t)token.ptr[index]);
        if (nibble < 0) {
            return false;
        }
        acc = (acc << 4u) | (uint64_t)nibble;
    }
    if (acc == 0u) {
        return false;
    }
    *out = acc;
    return true;
}

static bool dkline_take_hex16(core_str_t *rest, uint64_t *out) {
    core_str_t token;
    return dkline_take_token(rest, &token) && dkline_parse_hex16(token, out);
}

static bool dkline_decode_pct(core_str_t token, size_t *pos, uint8_t *out) {
    int high;
    int low;
    uint8_t byte;
    if (*pos + 2u >= token.len) {
        return false;
    }
    high = dkline_upper_hex_val((uint8_t)token.ptr[*pos + 1u]);
    low = dkline_upper_hex_val((uint8_t)token.ptr[*pos + 2u]);
    if (high < 0 || low < 0) {
        return false;
    }
    byte = (((uint32_t)high << 4u) | (uint32_t)low) & UINT8_MAX;
    if (byte == 0u || byte == '/' || (dkline_is_plain(byte) && !(byte == '-' && token.len == 3u))) {
        return false;
    }
    *out = byte;
    *pos += 3u;
    return true;
}

static bool dkline_decode_one(core_str_t token, size_t *pos, uint8_t *out) {
    uint8_t byte = (uint8_t)token.ptr[*pos];
    if (byte == '%') {
        return dkline_decode_pct(token, pos, out);
    }
    if (!dkline_is_plain(byte)) {
        return false;
    }
    *out = byte;
    *pos += 1u;
    return true;
}

static bool dkline_is_dash(core_str_t token) {
    return token.len == 1u && token.ptr[0] == '-';
}

static bool dkline_parse_name(core_str_t token, diskline *line) {
    size_t pos = 0;
    uint8_t out_len = 0;
    if (line->hidden == 1u) {
        return dkline_is_dash(token);
    }
    if (dkline_is_dash(token)) {
        return false;
    }
    while (pos < token.len) {
        if (out_len >= DISKLINE_NAME_MAX || !dkline_decode_one(token, &pos, &line->name[out_len])) {
            return false;
        }
        out_len++;
    }
    line->name_len = out_len;
    return true;
}

static bool dkline_at_end(core_str_t rest) {
    return rest.len == 2u && rest.ptr[0] == '.' && rest.ptr[1] == '\n';
}

static bool dkline_decode_path_pct(core_str_t token, size_t *pos, uint8_t *out) {
    int high;
    int low;
    uint8_t byte;
    if (*pos + 2u >= token.len) {
        return false;
    }
    high = dkline_upper_hex_val((uint8_t)token.ptr[*pos + 1u]);
    low = dkline_upper_hex_val((uint8_t)token.ptr[*pos + 2u]);
    if (high < 0 || low < 0) {
        return false;
    }
    byte = (((uint32_t)high << 4u) | (uint32_t)low) & UINT8_MAX;
    if (byte == 0u || byte == ':' || dkline_is_path_plain(byte)) {
        return false;
    }
    *out = byte;
    *pos += 3u;
    return true;
}

static bool dkline_decode_path_one(core_str_t token, size_t *pos, uint8_t *out) {
    uint8_t byte = (uint8_t)token.ptr[*pos];
    if (byte == '%') {
        return dkline_decode_path_pct(token, pos, out);
    }
    if (!dkline_is_path_plain(byte)) {
        return false;
    }
    *out = byte;
    *pos += 1u;
    return true;
}

static bool dkline_parse_path(core_str_t token, diskline *line) {
    size_t pos = 0;
    uint8_t out_len = 0;
    if (token.len == 0u) {
        return false;
    }
    while (pos < token.len) {
        if (out_len >= DISKLINE_PATH_MAX || !dkline_decode_path_one(token, &pos, &line->path[out_len])) {
            return false;
        }
        out_len++;
    }
    line->path_len = out_len;
    return true;
}

static bool dkline_read_free(core_str_t rest, diskline *line) {
    core_str_t token;
    line->kind = DISKLINE_FREE;
    return dkline_take_u8_max(&rest, DISKLINE_ROOT_MAX, &line->root)
        && dkline_take_u8_max(&rest, DISKLINE_STATE_UNREAD, &line->state)
        && dkline_take_u64(&rest, &line->free_bytes)
        && dkline_take_u64(&rest, &line->size_bytes)
        && dkline_take_u64(&rest, &line->floor_bytes)
        && dkline_take_token(&rest, &token)
        && dkline_parse_path(token, line)
        && dkline_at_end(rest) && dkline_line_valid(line);
}

static bool dkline_read_size_head(core_str_t *rest, diskline *line) {
    line->kind = DISKLINE_SIZE;
    return dkline_take_u8_max(rest, DISKLINE_ROOT_MAX, &line->root)
        && dkline_take_u8_max(rest, DISKLINE_STATE_DEPTH, &line->state)
        && dkline_take_hex16(rest, &line->number)
        && dkline_take_u64(rest, &line->bytes)
        && dkline_take_u64(rest, &line->rebuild)
        && dkline_take_u64(rest, &line->entries);
}

static bool dkline_read_name_fields(core_str_t rest, diskline *line) {
    core_str_t token;
    return dkline_take_u8_max(&rest, 1u, &line->hidden)
        && dkline_take_u8_max(&rest, 1u, &line->cut)
        && dkline_take_token(&rest, &token)
        && dkline_parse_name(token, line)
        && dkline_at_end(rest) && dkline_line_valid(line);
}

static bool dkline_read_found(core_str_t rest, diskline *line) {
    line->kind = DISKLINE_FOUND;
    return dkline_take_u8_max(&rest, DISKLINE_ROOT_MAX, &line->root)
        && dkline_take_hex16(&rest, &line->number)
        && dkline_read_name_fields(rest, line);
}

static bool dkline_read_size(core_str_t rest, diskline *line) {
    return dkline_read_size_head(&rest, line)
        && dkline_take_i64_nonneg(&rest, &line->newest_us)
        && dkline_take_u32(&rest, &line->took_ms)
        && dkline_read_name_fields(rest, line);
}

static bool dkline_read_gone(core_str_t rest, diskline *line) {
    line->kind = DISKLINE_GONE;
    return dkline_take_u8_max(&rest, DISKLINE_ROOT_MAX, &line->root)
        && dkline_take_hex16(&rest, &line->number)
        && dkline_at_end(rest);
}

static bool dkline_read_end(core_str_t rest, diskline *line) {
    line->kind = DISKLINE_END;
    return dkline_take_u8_max(&rest, DISKLINE_ROOT_MAX, &line->root)
        && dkline_take_u32(&rest, &line->folders)
        && dkline_take_u8_max(&rest, 1u, &line->done)
        && dkline_at_end(rest);
}

static bool dkline_dispatch_read(uint8_t letter, core_str_t rest, diskline *line) {
    if (letter == 'F') {
        return dkline_read_free(rest, line);
    }
    if (letter == 'S') {
        return dkline_read_size(rest, line);
    }
    if (letter == 'N') {
        return dkline_read_found(rest, line);
    }
    if (letter == 'G') {
        return dkline_read_gone(rest, line);
    }
    if (letter == 'E') {
        return dkline_read_end(rest, line);
    }
    return false;
}

static bool dkline_has_head(core_str_t text) {
    if (text.ptr == NULL || text.len < 6u || text.len > DISKLINE_MAX) {
        return false;
    }
    return core_str_starts_with(text, core_str_from_cstr("dk1 ")) && text.ptr[5] == ' ';
}

bool diskline_read(core_str_t text, diskline *line) {
    core_str_t rest;
    if (line == NULL) {
        return false;
    }
    memset(line, 0, sizeof *line);
    if (!dkline_has_head(text)) {
        return false;
    }
    rest = (core_str_t){text.ptr + 6u, text.len - 6u};
    if (!dkline_dispatch_read((uint8_t)text.ptr[4], rest, line)) {
        memset(line, 0, sizeof *line);
        return false;
    }
    return true;
}

bool diskline_next(core_str_t *rest, core_str_t *text) {
    const char *newline;
    size_t step;
    if (text != NULL) {
        *text = (core_str_t){NULL, 0};
    }
    if (rest == NULL || text == NULL || rest->ptr == NULL || rest->len == 0u) {
        return false;
    }
    newline = memchr(rest->ptr, '\n', rest->len);
    if (newline == NULL) {
        step = rest->len;
    } else {
        step = (size_t)(newline - rest->ptr) + 1u;
    }
    *text = (core_str_t){rest->ptr, step};
    rest->ptr += step;
    rest->len -= step;
    return true;
}
