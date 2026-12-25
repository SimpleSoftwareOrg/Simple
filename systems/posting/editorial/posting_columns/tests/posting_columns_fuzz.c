#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

enum {
    POSTING_COLUMNS_FUZZ_GUARD = 16,
    POSTING_COLUMNS_FUZZ_ROOM_MAX = 512,
    POSTING_COLUMNS_FUZZ_TAIL_MAX = 16384
};

static const uint64_t posting_columns_fuzz_conn = 13835058055282163719u;

static char posting_columns_fuzz_buf[POSTING_COLUMNS_FUZZ_GUARD + POSTING_COLUMNS_FUZZ_ROOM_MAX
                                     + POSTING_COLUMNS_FUZZ_GUARD];
static unsigned char posting_columns_fuzz_tail[POSTING_COLUMNS_FUZZ_TAIL_MAX];
static posting_columns_show posting_columns_fuzz_show;

static void posting_columns_fuzz_check_guards(size_t room) {
    for (size_t index = 0; index < POSTING_COLUMNS_FUZZ_GUARD; index++) {
        if ((unsigned char)posting_columns_fuzz_buf[index] != 0xA5u) {
            abort();
        }
        if ((unsigned char)posting_columns_fuzz_buf[POSTING_COLUMNS_FUZZ_GUARD + room + index] != 0x5Au) {
            abort();
        }
    }
}

static void posting_columns_fuzz_prepare_guards(size_t room) {
    memset(posting_columns_fuzz_buf, 0xA5, POSTING_COLUMNS_FUZZ_GUARD);
    memset(posting_columns_fuzz_buf + POSTING_COLUMNS_FUZZ_GUARD, 0xCC, room);
    memset(posting_columns_fuzz_buf + POSTING_COLUMNS_FUZZ_GUARD + room, 0x5A, POSTING_COLUMNS_FUZZ_GUARD);
}

static void posting_columns_fuzz_check_utf8(core_str_t text) {
    size_t offset = 0;
    while (offset < text.len) {
        unsigned char chunk[UTF8_MAX_LENGTH];
        size_t take = text.len - offset;
        if (take > UTF8_MAX_LENGTH) {
            take = UTF8_MAX_LENGTH;
        }
        memcpy(chunk, text.ptr + offset, take);
        size_t seq = json_utf8_seq_len(chunk, take);
        if (seq == 0u) {
            abort();
        }
        offset += seq;
    }
}

static void posting_columns_fuzz_check_channel(const uint8_t *data, size_t size) {
    size_t room = size > 0u ? (size_t)data[0] % 65u : 0u;
    uint8_t channel = size > 1u ? data[1] : 0u;
    core_str_t input = {size > 2u ? (const char *)(data + 2u) : NULL, size > 2u ? size - 2u : 0u};
    char *place = posting_columns_fuzz_buf + POSTING_COLUMNS_FUZZ_GUARD;
    posting_columns_fuzz_prepare_guards(room);
    core_str_t got = posting_columns_channel_words(input, channel, place, room);
    posting_columns_fuzz_check_guards(room);
    if (got.len > room || got.len > POSTING_COLUMNS_CHANNEL_BYTES) {
        abort();
    }
    if (got.len > 0u && (got.ptr[0] == ' ' || got.ptr[got.len - 1u] == ' ')) {
        abort();
    }
}

static void posting_columns_fuzz_check_beginning(const uint8_t *data, size_t size) {
    size_t room = size > 0u ? ((size_t)data[0] * 2u) : 0u;
    core_str_t input = {size > 1u ? (const char *)(data + 1u) : NULL, size > 1u ? size - 1u : 0u};
    char *place = posting_columns_fuzz_buf + POSTING_COLUMNS_FUZZ_GUARD;
    posting_columns_fuzz_prepare_guards(room);
    core_str_t got = posting_columns_beginning(input, place, room);
    posting_columns_fuzz_check_guards(room);
    if (got.len > room) {
        abort();
    }
    posting_columns_fuzz_check_utf8(got);
}

static void posting_columns_fuzz_fill_show(rows *builder, const void *subject) {
    posting_columns_put_show(builder, subject);
}

static void posting_columns_fuzz_build_show(const uint8_t *data, size_t size) {
    const char *text_ptr = size > 4u ? (const char *)(data + 4u) : NULL;
    size_t text_len = size > 4u ? size - 4u : 0u;
    uint32_t unread = 0u;
    if (size > 3u) {
        unread = (uint32_t)data[2] | ((uint32_t)data[3] << 8u);
    }
    posting_columns_fuzz_show = (posting_columns_show){
        .item = {
            .title = {text_ptr, text_len / 2u},
            .has_item_id = 1u,
            .has_post_id = 1u,
            .state = size > 0u ? data[0] : 0u,
        },
        .text = {text_ptr, text_len},
        .hash = {text_ptr, text_len},
        .channel_state = size > 1u ? data[1] : 0u,
        .unread = unread,
    };
}

static void posting_columns_fuzz_check_show(const uint8_t *data, size_t size) {
    rows_reply reply = {.fill_data = posting_columns_fuzz_fill_show,
                        .subject = &posting_columns_fuzz_show,
                        .table = &posting_columns_show_table};
    call_reply fixed = {0};
    rows_data parsed;
    rows_place bad = {0};
    uint32_t bytes = 0;
    posting_columns_fuzz_build_show(data, size);
    bytes = rows_prepare(&reply, posting_columns_fuzz_conn, &fixed);
    if (fixed.overflow != 0u || bytes > sizeof posting_columns_fuzz_tail) {
        return;
    }
    rows_fill_asked(&reply, &fixed, posting_columns_fuzz_tail);
    if (!rows_data_open(&parsed, posting_columns_fuzz_tail, bytes, &posting_columns_show_table)) {
        abort();
    }
    if (rows_data_idless(&parsed, &bad)) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (data == NULL) {
        return 0;
    }
    posting_columns_fuzz_check_channel(data, size);
    posting_columns_fuzz_check_beginning(data, size);
    posting_columns_fuzz_check_show(data, size);
    return 0;
}
