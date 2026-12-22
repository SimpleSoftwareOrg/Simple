#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/pull/pull.h"

static const unsigned char pull_digit_zero = '0';
static const unsigned char pull_digit_nine = '9';
static const unsigned char pull_space = ' ';
static const unsigned char pull_newline = '\n';

typedef struct pull_merge_word {
    const char *text;
    uint8_t merge;
} pull_merge_word;

static const pull_merge_word pull_merges[] = {
    {" MERGEABLE", PULL_MERGE_CLEAR}, {" CONFLICTING", PULL_MERGE_CONFLICT}, {" UNKNOWN", PULL_MERGE_UNKNOWN}};

static bool cleared(pull_state *into) {
    memset(into, 0, sizeof *into);
    return false;
}

static bool state_at(const unsigned char *bytes, size_t len, size_t *cursor, uint8_t *into) {
    if (len >= 5u && memcmp(bytes, "OPEN ", 5u) == 0) {
        *into = PULL_OPEN;
        *cursor = 5u;
        return true;
    }
    if (len >= 7u && memcmp(bytes, "MERGED ", 7u) == 0) {
        *into = PULL_MERGED;
        *cursor = 7u;
        return true;
    }
    if (len >= 7u && memcmp(bytes, "CLOSED ", 7u) == 0) {
        *into = PULL_CLOSED;
        *cursor = 7u;
        return true;
    }
    return false;
}

static bool number_at(const unsigned char *bytes, size_t len, size_t *cursor, uint16_t *into) {
    uint32_t value = 0;
    size_t start = *cursor;
    size_t count = 0;
    while (*cursor < len && bytes[*cursor] >= pull_digit_zero && bytes[*cursor] <= pull_digit_nine) {
        if (count == 4u) return false;
        value = value * 10u + (bytes[*cursor] - pull_digit_zero);
        (*cursor)++;
        count++;
    }
    if (count == 0u || value > PULL_COUNT_MAX) return false;
    if (count > 1u && bytes[start] == pull_digit_zero) return false;
    *into = value & UINT16_MAX;
    return true;
}

static bool counts_at(const unsigned char *bytes, size_t len, size_t *cursor, pull_state *into) {
    if (!number_at(bytes, len, cursor, &into->total)) return false;
    if (*cursor >= len || bytes[*cursor] != pull_space) return false;
    (*cursor)++;
    if (!number_at(bytes, len, cursor, &into->passed)) return false;
    if (*cursor >= len || bytes[*cursor] != pull_space) return false;
    (*cursor)++;
    return number_at(bytes, len, cursor, &into->pending);
}

static bool merge_at(const unsigned char *bytes, size_t len, size_t cursor, uint8_t *into) {
    size_t rest = len - cursor;
    if (rest == 0u) return true;
    for (size_t index = 0; index < sizeof pull_merges / sizeof pull_merges[0]; index++) {
        if (rest != strlen(pull_merges[index].text) || memcmp(bytes + cursor, pull_merges[index].text, rest) != 0) continue;
        *into = pull_merges[index].merge;
        return true;
    }
    return false;
}

static bool parse_line(const unsigned char *bytes, size_t line_len, pull_state *into) {
    size_t cursor = 0;
    uint32_t used;
    if (!state_at(bytes, line_len, &cursor, &into->state)) return false;
    if (!counts_at(bytes, line_len, &cursor, into)) return false;
    if (!merge_at(bytes, line_len, cursor, &into->merge)) return false;
    used = into->passed;
    used += into->pending;
    if (used > into->total) return false;
    into->failed = (into->total - used) & UINT16_MAX;
    return true;
}

bool pull_read(const unsigned char *bytes, size_t len, pull_state *into) {
    size_t line_len;
    if (into == NULL) return false;
    memset(into, 0, sizeof *into);
    if (bytes == NULL || len == 0u) return false;
    line_len = len;
    if (bytes[line_len - 1u] == pull_newline) line_len--;
    if (line_len == 0u) return false;
    if (parse_line(bytes, line_len, into)) return true;
    return cleared(into);
}

bool pull_same(const pull_state *one, const pull_state *two) {
    if (one == NULL || two == NULL) return false;
    if (one->state != two->state) return false;
    if (one->total != two->total || one->passed != two->passed) return false;
    if (one->failed != two->failed || one->pending != two->pending) return false;
    return true;
}
