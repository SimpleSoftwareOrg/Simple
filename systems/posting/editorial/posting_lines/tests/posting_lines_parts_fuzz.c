#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void posting_lines_fuzz_must(bool holds) {
    if (!holds) abort();
}

static const char *const POSTING_LINES_FUZZ_LABELS[POSTING_PARTS] = {
    " none=", " reason=", " action=", " do=", " pub_id=", " proposed=", " channel=", " rev=",
    " state=", " hash=", " button=", " place=", " after=", " written=", " online="
};

static void posting_lines_fuzz_check_spans(const posting_view_buf *buf) {
    const posting_parts *parts = buf->parts;
    for (uint32_t first = 1u; first < POSTING_PARTS; first++) {
        core_str_t text = posting_view_buf_part_of(buf, (posting_part)first);
        posting_part_span span = parts->spans[first];
        if (buf->overflow) {
            posting_lines_fuzz_must(text.len == 0u);
            continue;
        }
        if (span.start == 0u && span.end == 0u) continue;
        posting_lines_fuzz_must(span.start <= span.end && span.end <= buf->used);
        posting_lines_fuzz_must(text.len == (size_t)(span.end - span.start));
        for (uint32_t second = first + 1u; second < POSTING_PARTS; second++) {
            posting_part_span other = parts->spans[second];
            if (other.start == 0u && other.end == 0u) continue;
            posting_lines_fuzz_must(span.end <= other.start || other.end <= span.start);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char with_room[128];
    static char plain_room[128];
    posting_parts parts = {0};
    size_t cap;
    posting_view_buf with_buf;
    posting_view_buf plain_buf;
    if (size < 2u) return 0;
    cap = (size_t)(data[0] % sizeof with_room);
    with_buf = (posting_view_buf){.data = with_room, .cap = cap, .parts = &parts};
    plain_buf = (posting_view_buf){.data = plain_room, .cap = cap, .parts = NULL};
    for (size_t idx = 1u; idx + 1u < size; idx += 2u) {
        posting_part part = (posting_part)(data[idx] % (POSTING_PARTS + 2u));
        const char *label = POSTING_LINES_FUZZ_LABELS[part < POSTING_PARTS ? part : 0u];
        char byte = (char)('a' + (data[idx + 1u] % 26u));
        posting_view_buf_part(&with_buf, part, label);
        posting_view_buf_cstr(&plain_buf, label);
        posting_view_buf_raw(&with_buf, &byte, 1u);
        posting_view_buf_raw(&plain_buf, &byte, 1u);
    }
    posting_view_buf_part_end(&with_buf);
    posting_lines_fuzz_must(with_buf.overflow == plain_buf.overflow);
    posting_lines_fuzz_must(with_buf.used == plain_buf.used);
    posting_lines_fuzz_must(memcmp(with_room, plain_room, with_buf.used) == 0);
    posting_lines_fuzz_check_spans(&with_buf);
    return 0;
}
