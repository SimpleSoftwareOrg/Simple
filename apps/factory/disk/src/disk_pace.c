#include "apps/factory/disk/disk_pace.h"

#include <string.h>

#include "lib/base/core/units.h"

enum {
    DISK_PACE_WORK_MS = 20,
    DISK_PACE_PRESSURE_HIGH = 20,
    DISK_PACE_FACTOR_HIGH = 4,
    DISK_PACE_REST_MAX_MS = 2000,
    DISK_PACE_REFRESH_MS = 1000,
    DISK_PACE_PCT_MAX = 100
};

enum { DISK_PACE_TENTHS_AT = 1, DISK_PACE_HUNDREDTHS_AT, DISK_PACE_TAIL_BYTES };

static bool disk_pace_is_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static bool disk_pace_check_tail(const char *text, size_t pos, size_t len, uint32_t whole) {
    if (pos + DISK_PACE_HUNDREDTHS_AT >= len || text[pos] != '.') {
        return false;
    }
    unsigned char frac_one = (unsigned char)text[pos + DISK_PACE_TENTHS_AT];
    unsigned char frac_two = (unsigned char)text[pos + DISK_PACE_HUNDREDTHS_AT];
    if (!disk_pace_is_digit(frac_one) || !disk_pace_is_digit(frac_two)) {
        return false;
    }
    bool end_ok = pos + DISK_PACE_TAIL_BYTES == len || text[pos + DISK_PACE_TAIL_BYTES] == ' ' || text[pos + DISK_PACE_TAIL_BYTES] == '\n';
    bool pct_ok = whole < DISK_PACE_PCT_MAX || (frac_one == (unsigned char)'0' && frac_two == (unsigned char)'0');
    return end_ok && pct_ok;
}

static uint32_t disk_pace_parse_value(const char *text, size_t pos, size_t len) {
    uint32_t whole = 0u;
    size_t digits = 0u;
    while (pos < len && disk_pace_is_digit((unsigned char)text[pos])) {
        whole = whole * CORE_DECIMAL_BASE + (uint32_t)((unsigned char)text[pos] - (unsigned char)'0');
        if (whole > DISK_PACE_PCT_MAX) {
            return 0u;
        }
        digits++;
        pos++;
    }
    if (digits == 0u || !disk_pace_check_tail(text, pos, len, whole)) {
        return 0u;
    }
    return whole;
}

static uint32_t disk_pace_parse_line(const char *text, size_t start, size_t end, const char *key) {
    size_t key_len = strlen(key);
    size_t pos = start;
    while (pos + key_len <= end) {
        if (memcmp(text + pos, key, key_len) == 0) {
            return disk_pace_parse_value(text, pos + key_len, end);
        }
        if (pos + 1u >= end) {
            return 0u;
        }
        const void *space = memchr(text + pos + 1u, ' ', end - pos - 1u);
        if (space == NULL) {
            return 0u;
        }
        pos = (size_t)((const char *)space - text);
    }
    return 0u;
}

static uint32_t disk_pace_parse_key(const char *text, size_t len, const char *key) {
    static const char prefix[] = "some ";
    size_t prefix_len = sizeof prefix - 1u;
    size_t pos = 0u;
    if (text == NULL || len == 0u) {
        return 0u;
    }
    while (pos < len) {
        const void *newline = memchr(text + pos, '\n', len - pos);
        size_t line_end = newline == NULL ? len : (size_t)((const char *)newline - text);
        if (line_end - pos >= prefix_len && memcmp(text + pos, prefix, prefix_len) == 0) {
            return disk_pace_parse_line(text, pos + prefix_len - 1u, line_end, key);
        }
        pos = newline == NULL ? len : line_end + 1u;
    }
    return 0u;
}

uint32_t disk_pace_parse_pressure(const char *text, size_t len) {
    return disk_pace_parse_key(text, len, " avg10=");
}

uint32_t disk_pace_parse_pressure_avg60(const char *text, size_t len) {
    return disk_pace_parse_key(text, len, " avg60=");
}

void disk_pace_set_high(disk_pace_t *pace, uint32_t high) {
    pace->pressure_high = high > 0u ? high : DISK_PACE_PRESSURE_HIGH;
}

void disk_pace_start(disk_pace_t *pace, uint64_t now_ms, uint64_t limit_ms) {
    pace->start_ms = now_ms;
    pace->limit_ms = limit_ms;
    pace->work_start_ms = now_ms;
    pace->pressure_ms = 0u;
    pace->pressure = 0u;
    pace->pressure_high = DISK_PACE_PRESSURE_HIGH;
    pace->has_pressure = false;
}

bool disk_pace_need_pressure(const disk_pace_t *pace, uint64_t now_ms) {
    if (!pace->has_pressure) {
        return true;
    }
    return now_ms >= pace->pressure_ms && now_ms - pace->pressure_ms >= DISK_PACE_REFRESH_MS;
}

void disk_pace_set_pressure(disk_pace_t *pace, uint64_t now_ms, uint32_t pressure) {
    pace->pressure_ms = now_ms;
    pace->pressure = pressure;
    pace->has_pressure = true;
}

static uint64_t disk_pace_factor(const disk_pace_t *pace) {
    if (pace->has_pressure && pace->pressure >= pace->pressure_high) {
        return DISK_PACE_FACTOR_HIGH;
    }
    return 1u;
}

uint64_t disk_pace_rest(const disk_pace_t *pace, uint64_t now_ms, bool *stop) {
    uint64_t elapsed = now_ms >= pace->start_ms ? now_ms - pace->start_ms : 0u;
    uint64_t worked = now_ms >= pace->work_start_ms ? now_ms - pace->work_start_ms : 0u;
    if (elapsed >= pace->limit_ms) {
        *stop = true;
        return 0u;
    }
    *stop = false;
    if (worked < DISK_PACE_WORK_MS) {
        return 0u;
    }
    uint64_t factor = disk_pace_factor(pace);
    uint64_t want = worked >= DISK_PACE_REST_MAX_MS ? DISK_PACE_REST_MAX_MS : worked * factor;
    if (want > DISK_PACE_REST_MAX_MS) {
        want = DISK_PACE_REST_MAX_MS;
    }
    uint64_t left = pace->limit_ms - elapsed;
    return want > left ? left : want;
}

void disk_pace_resume(disk_pace_t *pace, uint64_t now_ms) {
    pace->work_start_ms = now_ms;
}
