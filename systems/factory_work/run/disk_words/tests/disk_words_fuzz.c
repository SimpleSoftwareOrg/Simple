#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/disk_words/disk_words.h"

enum { FUZZ_FREE_KIND = 0, FUZZ_SIZE_KIND = 1, FUZZ_SAME_KIND = 2 };

static disk_book fuzz_book;
static char fuzz_room[DISK_WORDS_BYTES + 16];

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static size_t fuzz_take_record(const uint8_t *data, size_t size, size_t pos, int64_t time_us) {
    uint8_t kind = data[pos] % 3u;
    size_t body = 0;
    size_t avail = size - pos - 1u;
    ev_head head;
    ev_bytes payload;
    body = avail > 128u ? 128u : avail;
    if (body > 0u) body = (data[pos] % (body + 1u));
    head = (ev_head){.time_us = time_us, .len = body & UINT32_MAX};
    payload = (ev_bytes){.bytes = data + pos + 1u, .len = body & UINT32_MAX};
    if (kind == FUZZ_FREE_KIND) disk_book_on_free(&fuzz_book, &head, payload);
    else if (kind == FUZZ_SIZE_KIND) disk_book_on_size(&fuzz_book, &head, payload);
    else disk_book_on_same(&fuzz_book, &head, payload);
    return pos + 1u + body;
}

static void fuzz_check_text(core_str_t text) {
    fuzz_require(text.len <= DISK_WORDS_BYTES);
    for (size_t idx = 0; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        fuzz_require(byte == '\n' || (byte >= 0x20u && byte <= 0x7Eu));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    int64_t now_us = INT64_C(1700000000000000);
    core_buf_t text;
    disk_words_view view = {.book = &fuzz_book, .now_us = now_us};
    disk_book_init(&fuzz_book);
    if (size >= 4u) {
        view.watch = data[0];
        view.failures = data[1];
        view.looking = data[2];
        view.last_read_us = now_us - (int64_t)data[3] * INT64_C(60000000);
        pos = 4u;
    }
    while (pos < size) {
        pos = fuzz_take_record(data, size, pos, now_us - (int64_t)(size - pos) * INT64_C(1000000));
    }
    fuzz_require(core_buf_init(&text, fuzz_room, sizeof fuzz_room));
    disk_words_say(&text, &view);
    fuzz_require(!core_buf_overflow(&text));
    fuzz_check_text(core_buf_str(&text));
    return 0;
}
