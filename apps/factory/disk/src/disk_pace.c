#include "apps/factory/disk/disk_pace.h"

#include <string.h>

enum {
    DISK_PACE_WORK_MS = 20,
    DISK_PACE_PRESSURE_HIGH = 20,
    DISK_PACE_FACTOR_HIGH = 4,
    DISK_PACE_REST_MAX_MS = 2000,
    DISK_PACE_REFRESH_MS = 1000,
    DISK_PACE_PCT_MAX = 100
};

static bool disk_pace_is_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static bool disk_pace_check_tail(const char *text, size_t pos, size_t len, uint32_t whole) {
    if (pos + 2u >= len || text[pos] != '.') {
        return false;
    }
    unsigned char frac_one = (unsigned char)text[pos + 1u];
    unsigned char frac_two = (unsigned char)text[pos + 2u];
    if (!disk_pace_is_digit(frac_one) || !disk_pace_is_digit(frac_two)) {
        return false;
    }
    bool end_ok = pos + 3u == len || text[pos + 3u] == ' ' || text[pos + 3u] == '\n';
    bool pct_ok = whole < DISK_PACE_PCT_MAX || (frac_one == (unsigned char)'0' && frac_two == (unsigned char)'0');
    return end_ok && pct_ok;
}

static uint32_t disk_pace_parse_value(const char *text, size_t pos, size_t len) {
    uint32_t whole = 0u;
    size_t digits = 0u;
    while (pos < len && disk_pace_is_digit((unsigned char)text[pos])) {
        whole = whole * 10u + (uint32_t)((unsigned char)text[pos] - (unsigned char)'0');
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

uint32_t disk_pace_parse_pressure(const char *text, size_t len) {
    static const char prefix[] = "some avg10=";
    size_t prefix_len = sizeof prefix - 1u;
    size_t pos = 0u;
    if (text == NULL || len == 0u) {
        return 0u;
    }
    while (pos < len) {
        size_t rem = len - pos;
        if (rem >= prefix_len && memcmp(text + pos, prefix, prefix_len) == 0) {
            return disk_pace_parse_value(text, pos + prefix_len, len);
        }
        const void *newline = memchr(text + pos, '\n', rem);
        if (newline == NULL) {
            return 0u;
        }
        pos = (size_t)((const char *)newline - text) + 1u;
    }
    return 0u;
}

void disk_pace_start(disk_pace_t *pace, uint64_t now_ms, uint64_t limit_ms) {
    pace->start_ms = now_ms;
    pace->limit_ms = limit_ms;
    pace->work_start_ms = now_ms;
    pace->pressure_ms = 0u;
    pace->pressure = 0u;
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
    uint64_t factor = (pace->has_pressure && pace->pressure >= DISK_PACE_PRESSURE_HIGH) ? DISK_PACE_FACTOR_HIGH : 1u;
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
