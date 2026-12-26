#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/agentrow/tests/agentrow_samples.h"

enum { FUZZ_HEAD = 2, FUZZ_TEXT = 8192, FUZZ_ROOM = 1 << 20, FUZZ_PIECES = 16 };

static const char *const fuzz_parts[] = {
    "{", "}", "[", "]", ",", ":", "\n", "\"type\":", "\"event\":", "\"result\"", "\"result\":{", "\"subtype\":\"success\"",
    "\"is_error\":false", "\"is_error\":true", "\"status\":\"SUCCESS\"", "\"error\":\"", "\"error\":{", "\"message\":\"", "quota",
    "Unauthorized", "\"", "\"text\"", "\"error\"", "\"sessionID\":\"s\"", "\"session_id\":7", "\"conversation_id\":\"c\"",
    "{\"type\":\"result\",", "{\"event\":\"result\",\"result\":{", "{\"type\":\"error\",\"error\":{", "\"authentication_failed\"",
    "{\"type\":\"rate_limit_event\",\"rate_limit_info\":{\"status\":\"rejected\",\"resetsAt\":", "19.0", "null", "}}\n", "\\u00", "x",
};

static char fuzz_text[FUZZ_TEXT];
static char fuzz_whole[FUZZ_ROOM];
static char fuzz_split[FUZZ_ROOM];
static agentrow_scan fuzz_scan;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void agentrow_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t agentrow_fuzz_text(bool parts, core_str_t bytes) {
    core_buf_t into;
    if (!parts) {
        return bytes;
    }
    agentrow_fuzz_require(core_buf_init(&into, fuzz_text, sizeof fuzz_text));
    for (size_t place = 0; place < bytes.len && !core_buf_overflow(&into); place++) {
        size_t part = (size_t)(uint8_t)bytes.ptr[place] % (sizeof fuzz_parts / sizeof fuzz_parts[0]);
        core_buf_put_str(&into, core_str_from_cstr(fuzz_parts[part]));
    }
    return core_buf_str(&into);
}

static uint64_t agentrow_fuzz_read(core_buf_t *into, const agentrow *row, core_str_t text, size_t piece) {
    agentrow_fuzz_require(agentrow_begin(&fuzz_scan, row));
    agentrow_fuzz_require(agentrow_samples_put(into, &fuzz_scan, text, piece));
    return fuzz_scan.broken;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t whole;
    core_buf_t split;
    core_str_t text;
    const agentrow *row;
    uint64_t broken;
    if (size < FUZZ_HEAD || size > FUZZ_TEXT) {
        return 0;
    }
    row = agentrow_at((data[0] >> 1u) % 3u);
    text = agentrow_fuzz_text((data[0] & 1u) != 0u, (core_str_t){(const char *)data + FUZZ_HEAD, size - FUZZ_HEAD});
    agentrow_fuzz_require(core_buf_init(&whole, fuzz_whole, sizeof fuzz_whole));
    agentrow_fuzz_require(core_buf_init(&split, fuzz_split, sizeof fuzz_split));
    broken = agentrow_fuzz_read(&whole, row, text, FUZZ_ROOM);
    agentrow_fuzz_require(agentrow_fuzz_read(&split, row, text, 1u + data[1] % FUZZ_PIECES) == broken);
    agentrow_fuzz_require(core_str_eq(core_buf_str(&whole), core_buf_str(&split)));
    return 0;
}
