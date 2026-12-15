#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { DECIMAL_BASE = 10 };

static const char UNIT[] = "bytes=";

static size_t digits_from(media_bytes text, size_t from, uint64_t *value) {
    size_t index = from;
    uint64_t total = 0;
    while (index < text.len && text.bytes[index] >= '0' && text.bytes[index] <= '9') {
        uint64_t digit = (uint64_t)text.bytes[index] - '0';
        total = total > (UINT64_MAX - digit) / DECIMAL_BASE ? UINT64_MAX : total * DECIMAL_BASE + digit;
        index++;
    }
    *value = total;
    return index;
}

static media_range suffix(media_bytes text) {
    media_range range = {.form = MEDIA_RANGE_LAST, .first = 0, .last = 0};
    size_t end = digits_from(text, 1u, &range.last);
    return end > 1u && end == text.len ? range : (media_range){.form = MEDIA_RANGE_NONE};
}

static media_range spanning(media_bytes text) {
    media_range range = {.form = MEDIA_RANGE_FROM, .first = 0, .last = UINT64_MAX};
    size_t dash = digits_from(text, 0, &range.first);
    size_t end;
    if (dash == 0 || dash >= text.len || text.bytes[dash] != '-') return (media_range){.form = MEDIA_RANGE_NONE};
    if (dash + 1u == text.len) return range;
    end = digits_from(text, dash + 1u, &range.last);
    if (end != text.len || range.last < range.first) return (media_range){.form = MEDIA_RANGE_NONE};
    return range;
}

media_range media_range_parse(const unsigned char *bytes, size_t len) {
    size_t unit = sizeof UNIT - 1u;
    media_bytes text;
    if (bytes == NULL || len <= unit) return (media_range){.form = MEDIA_RANGE_NONE};
    if (!media_bytes_equal_folded((media_bytes){.bytes = bytes, .len = unit}, core_str_from_cstr(UNIT))) {
        return (media_range){.form = MEDIA_RANGE_NONE};
    }
    text = (media_bytes){.bytes = bytes + unit, .len = len - unit};
    return text.bytes[0] == '-' ? suffix(text) : spanning(text);
}

media_span media_range_apply(media_range range, uint64_t total) {
    media_span span = {.reach = MEDIA_REACH_WHOLE, .first = 0, .bytes = total};
    if (range.form == MEDIA_RANGE_NONE) return span;
    span.reach = MEDIA_REACH_PART;
    if (range.form == MEDIA_RANGE_LAST) {
        span.bytes = range.last < total ? range.last : total;
        span.first = total - span.bytes;
    } else {
        span.first = range.first < total ? range.first : total;
        span.bytes = range.last < total - 1u ? range.last - span.first + 1u : total - span.first;
    }
    if (total == 0 || span.bytes == 0 || span.first >= total) return (media_span){.reach = MEDIA_REACH_PAST};
    return span;
}
