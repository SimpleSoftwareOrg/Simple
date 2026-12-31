#include "tools/machinewatch/timerutil.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"

enum { SECONDS_PER_DAY = 86400, FIRST_DAY_YEAR_1 = -719162, LAST_DAY_YEAR_9999 = 2932896, NUMBER_ROOM = 64 };

static bool push_byte(timerutil_words *out, char byte) {
    if (out->used >= out->cap) return false;
    out->storage[out->used] = byte;
    out->used++;
    return true;
}

static bool read_single(core_str_t line, size_t *pos, timerutil_words *out) {
    (*pos)++;
    while (*pos < line.len) {
        char byte = line.ptr[*pos];
        (*pos)++;
        if (byte == '\'') return true;
        if (!push_byte(out, byte)) return false;
    }
    return false;
}

static bool read_double_char(core_str_t line, size_t *pos, timerutil_words *out) {
    char byte = line.ptr[*pos];
    (*pos)++;
    if (byte == '\\' && *pos < line.len) {
        char next = line.ptr[*pos];
        if (next == '\\' || next == '"' || next == '$' || next == '`') {
            (*pos)++;
            return push_byte(out, next);
        }
    }
    return push_byte(out, byte);
}

static bool read_double(core_str_t line, size_t *pos, timerutil_words *out) {
    (*pos)++;
    while (*pos < line.len) {
        if (line.ptr[*pos] == '"') {
            (*pos)++;
            return true;
        }
        if (!read_double_char(line, pos, out)) return false;
    }
    return false;
}

static bool read_one_char(core_str_t line, size_t *pos, timerutil_words *out) {
    char byte = line.ptr[*pos];
    if (byte == '\'') return read_single(line, pos, out);
    if (byte == '"') return read_double(line, pos, out);
    if (byte == '\\') {
        (*pos)++;
        if (*pos >= line.len) return false;
        byte = line.ptr[*pos];
    }
    (*pos)++;
    return push_byte(out, byte);
}

static bool read_word(core_str_t line, size_t *pos, timerutil_words *out) {
    size_t start = out->used;
    while (*pos < line.len && line.ptr[*pos] != ' ' && line.ptr[*pos] != '\t' && line.ptr[*pos] != '\r') {
        if (!read_one_char(line, pos, out)) return false;
    }
    if (out->count >= out->max_items) return false;
    out->items[out->count] = (core_str_t){out->storage + start, out->used - start};
    out->count++;
    return push_byte(out, '\0');
}

bool timerutil_split_words(core_str_t line, timerutil_words *out) {
    size_t pos = 0;
    out->used = 0;
    out->count = 0;
    while (pos < line.len) {
        char byte = line.ptr[pos];
        if (byte == ' ' || byte == '\t' || byte == '\r') {
            pos++;
            continue;
        }
        if (byte == '#') break;
        if (!read_word(line, &pos, out)) return false;
    }
    return true;
}

bool timerutil_format_utc(int64_t epoch_s, char out[TIMERUTIL_STAMP_BYTES]) {
    int64_t days = epoch_s / SECONDS_PER_DAY;
    int64_t rem = epoch_s % SECONDS_PER_DAY;
    if (rem < 0) {
        rem += SECONDS_PER_DAY;
        days--;
    }
    if (days < FIRST_DAY_YEAR_1 || days > LAST_DAY_YEAR_9999) return false;
    int32_t day = (int32_t)days;
    if (eutime_day_to_text(day, out, TIMERUTIL_STAMP_BYTES) != EUTIME_DAY_TEXT_BYTES) return false;
    out[10] = 'T';
    if (eutime_clock_to_text((int32_t)rem, out + 11, TIMERUTIL_STAMP_BYTES - 11u) != EUTIME_CLOCK_TEXT_BYTES) {
        return false;
    }
    out[19] = 'Z';
    out[20] = '\0';
    return true;
}

bool timerutil_expand_home(core_str_t path, const char *home, char *out, size_t cap) {
    if (path.len == 0u || cap == 0u) return false;
    if (path.ptr[0] != '~' || (path.len > 1u && path.ptr[1] != '/')) {
        return timerutil_copy_cstr(path, out, cap);
    }
    if (home == NULL || home[0] == '\0') return false;
    size_t home_len = strlen(home);
    size_t tail_len = path.len - 1u;
    if (home_len + tail_len + 1u > cap) return false;
    memcpy(out, home, home_len);
    if (tail_len > 0u) memcpy(out + home_len, path.ptr + 1, tail_len);
    out[home_len + tail_len] = '\0';
    return true;
}

static bool looks_like_decimal(core_str_t text) {
    if (text.len == 0u || text.len >= NUMBER_ROOM) return false;
    unsigned char first = (unsigned char)text.ptr[0];
    if (!core_ascii_digit(first) && first != '-' && first != '+' && first != '.') return false;
    for (size_t idx = 0; idx < text.len; idx++) {
        if (text.ptr[idx] == 'x' || text.ptr[idx] == 'X') return false;
    }
    return true;
}

bool timerutil_parse_f64(core_str_t text, double *value) {
    char buf[NUMBER_ROOM];
    char *end = NULL;
    if (!looks_like_decimal(text)) return false;
    memcpy(buf, text.ptr, text.len);
    buf[text.len] = '\0';
    errno = 0;
    double parsed = strtod(buf, &end);
    if (errno != 0 || end != buf + text.len || !isfinite(parsed)) return false;
    *value = parsed;
    return true;
}

bool timerutil_copy_cstr(core_str_t text, char *out, size_t cap) {
    if (cap == 0u || text.len + 1u > cap) return false;
    if (text.len > 0u) memcpy(out, text.ptr, text.len);
    out[text.len] = '\0';
    return true;
}
