#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/outside/shared/outside_steady/outside_steady.h"
#include "systems/outside/shared/outside_steady/src/outside_steady_internal.h"

static const char ROWS_END[] = "],\"success\":true,\"meta\":{\"served_by\":\"";

typedef struct steady_meta {
    steady_span sql_duration;
    steady_span duration;
} steady_meta;

static void pass_rows(steady_reader *reader) {
    size_t len = sizeof ROWS_END - 1u;
    while (!reader->broken && reader->len - reader->place >= len) {
        const unsigned char *from = &reader->bytes[reader->place];
        const unsigned char *found = memchr(from, ROWS_END[0], reader->len - reader->place - len + 1u);
        if (found == NULL) break;
        reader->place += (size_t)(found - from);
        if (memcmp(found, ROWS_END, len) == 0) return;
        reader->place++;
    }
    reader->broken = true;
}

static void read_place(steady_reader *reader) {
    steady_text(reader, ROWS_END);
    steady_word(reader);
    steady_text(reader, "\",\"served_by_region\":\"");
    steady_word(reader);
    steady_text(reader, "\",\"served_by_colo\":\"");
    steady_word(reader);
    steady_text(reader, "\",\"served_by_primary\":");
}

static steady_meta read_meta(steady_reader *reader) {
    steady_meta meta;
    steady_text(reader, "true,\"timings\":{\"sql_duration_ms\":");
    meta.sql_duration = steady_number(reader);
    steady_text(reader, "},\"duration\":");
    meta.duration = steady_number(reader);
    steady_text(reader, ",\"changes\":0,\"last_row_id\":");
    (void)steady_digits(reader);
    steady_text(reader, ",\"changed_db\":false,\"size_after\":");
    (void)steady_digits(reader);
    steady_text(reader, ",\"rows_read\":");
    (void)steady_digits(reader);
    steady_text(reader, ",\"rows_written\":0,\"total_attempts\":");
    (void)steady_digits(reader);
    steady_text(reader, "}}],\"errors\":[],\"messages\":[],\"success\":true}");
    return meta;
}

size_t outside_steady_d1(unsigned char *bytes, size_t len) {
    steady_reader reader = {.bytes = bytes, .len = len, .place = 0, .broken = bytes == NULL};
    steady_meta meta;
    steady_text(&reader, "{\"result\":[{\"results\":[");
    pass_rows(&reader);
    read_place(&reader);
    meta = read_meta(&reader);
    if (!steady_ended(&reader)) return len;
    len = steady_zero(bytes, len, meta.duration);
    return steady_zero(bytes, len, meta.sql_duration);
}
