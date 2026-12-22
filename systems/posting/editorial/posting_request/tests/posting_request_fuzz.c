#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_request/posting_request.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static _Alignas(16) unsigned char request_fuzz_memory[262144];
static char request_fuzz_words[4096];

static void request_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void request_fuzz_edit(args_reader *reader) {
    posting_request_edit input = {0};
    uint8_t reason = 0;
    if (!posting_request_read_edit(reader, &input, &reason)) return;
    request_fuzz_require(input.event.text_bytes <= EDITORIAL_TEXT_MAX && input.event.image_count <= EDITORIAL_IMAGES_MAX);
    request_fuzz_require(!input.given_inline || input.text.len == input.event.text_bytes);
}

static void request_fuzz_approve(args_reader *reader) {
    static posting_request_pair pairs[POSTING_APPROVE_PERIOD_MAX];
    posting_request_period period = {0};
    uint8_t reason = 0;
    (void)posting_request_read_pair(reader, &pairs[0]);
    if (!posting_request_read_period(reader, pairs, &period, &reason)) {
        request_fuzz_require(reason != 0);
        return;
    }
    request_fuzz_require(period.count <= POSTING_APPROVE_PERIOD_MAX && period.from_utc <= period.to_utc);
}

static void request_fuzz_note(args_reader *reader) {
    editorial_note_wanted event = {0};
    core_str_t note = {NULL, 0};
    uint8_t reason = 0;
    if (!posting_request_read_note(reader, &event, &note, &reason)) return;
    request_fuzz_require(event.reason >= 1 && event.reason <= 4 && event.note_bytes <= EDITORIAL_NOTE_MAX);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char input[16384];
    size_t length = size < sizeof input ? size : sizeof input;
    core_arena_t arena;
    core_buf_t words;
    args_reader reader;
    if (length > 0) memcpy(input, data, length);
    request_fuzz_require(core_arena_init(&arena, request_fuzz_memory, sizeof request_fuzz_memory));
    request_fuzz_require(core_buf_init(&words, request_fuzz_words, sizeof request_fuzz_words));
    if (!args_open(&reader, &arena, (core_str_t){input, length}, &words)) {
        (void)posting_request_text_not_utf8((core_str_t){input, length}, &arena);
        return 0;
    }
    request_fuzz_edit(&reader);
    request_fuzz_approve(&reader);
    request_fuzz_note(&reader);
    return 0;
}
