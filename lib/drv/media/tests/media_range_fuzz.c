#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_past(media_range range, media_span span, uint64_t total) {
    bool beyond = range.form == MEDIA_RANGE_FROM ? range.first >= total : range.last == 0;
    require(span.first == 0 && span.bytes == 0);
    require(total == 0 || beyond);
}

static void check_part(media_range range, media_span span, uint64_t total) {
    require(span.reach == MEDIA_REACH_PART);
    require(span.bytes >= 1 && span.first < total && span.bytes <= total - span.first);
    require(range.form != MEDIA_RANGE_FROM || span.first == range.first);
    require(range.form != MEDIA_RANGE_LAST || span.first + span.bytes == total);
}

static void check_span(media_range range, uint64_t total) {
    media_span span = media_range_apply(range, total);
    if (range.form == MEDIA_RANGE_NONE) {
        require(span.reach == MEDIA_REACH_WHOLE && span.first == 0 && span.bytes == total);
    } else if (span.reach == MEDIA_REACH_PAST) {
        check_past(range, span, total);
    } else {
        check_part(range, span, total);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t total = 0;
    media_range range;
    if (size < sizeof total) return 0;
    memcpy(&total, data, sizeof total);
    range = media_range_parse(data + sizeof total, size - sizeof total);
    require(range.form != MEDIA_RANGE_FROM || range.first <= range.last);
    check_span(range, total);
    check_span(range, total % (MEDIA_TOTAL_BYTES_MAX + 1u));
    check_span(range, 0);
    return 0;
}
