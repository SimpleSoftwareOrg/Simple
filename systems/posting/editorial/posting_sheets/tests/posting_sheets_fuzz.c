#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { SHEETS_FUZZ_HEAD = 8, SHEETS_FUZZ_GUARD = 16 };

static unsigned char fuzz_place[ROWS_TAIL_MAX + SHEETS_FUZZ_GUARD];
static posting_columns_show fuzz_post;
static posting_columns_waiting fuzz_waiting;
static posting_page_show_work fuzz_work;

static void fuzz_fill_post(rows *builder, const void *subject) {
    const posting_columns_show *post = subject;
    static const posting_page_show_input input;
    posting_page_show_room room = {.work = &fuzz_work, .place_total = 1u};
    const posting_page_show_source page = {.input = &input, .room = &room};
    static posting_sheets_whole whole;
    whole = (posting_sheets_whole){.page = &page, .work = &fuzz_work, .plan = {.notes_fit = 1u, .places_fit = 1u}, .source = {.text = post->text}};
    fuzz_work.show = *post;
    fuzz_work.notes[0] = (posting_columns_note){.note_id = core_str_from_cstr("1"), .text = post->text};
    fuzz_work.places[0] = (posting_columns_place){.has_item_id = 1u, .channel = post->text, .says = post->text, .state = post->item.state};
    posting_sheets_put_whole(builder, &whole);
}

static void fuzz_fill_waiting(rows *builder, const void *subject) {
    const posting_sheets_source source = {.text = fuzz_waiting.item.title};
    const posting_sheets_line line = {.row = subject, .source = &source, .wants_looks = true};
    posting_sheets_put_row(builder, &line);
}

static void fuzz_check(const rows_reply *reply, const rows_table *table, uint32_t capacity) {
    rows_data data;
    rows_place bad = {0};
    uint32_t bytes = 0u;
    memset(fuzz_place + capacity, 0x5a, SHEETS_FUZZ_GUARD);
    if (!rows_collect(reply, fuzz_place, capacity, &bytes) && bytes != 0u) abort();
    if (bytes > capacity || !rows_data_open(&data, fuzz_place, bytes, table)) abort();
    if (rows_data_unnamed(&data, &bad) || rows_data_idless(&data, &bad)) abort();
    for (uint32_t index = 0u; index < SHEETS_FUZZ_GUARD; index++) {
        if (fuzz_place[capacity + index] != 0x5au) abort();
    }
}

static posting_columns_item fuzz_item(const uint8_t *data, core_str_t text) {
    return (posting_columns_item){.title = text, .channel = text, .leaves_words = text, .needs = text, .step = text,
                                  .leaves = (int64_t)data[3] - 1, .night = data[4], .has_item_id = data[5] & 1u, .has_post_id = data[5] >> 1u & 1u,
                                  .has_night = data[5] >> 2u & 1u, .state = data[0], .test = data[5] >> 3u & 1u};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const rows_reply post = {.fill = fuzz_fill_post, .subject = &fuzz_post};
    const rows_reply waiting = {.fill = fuzz_fill_waiting, .subject = &fuzz_waiting};
    core_str_t text;
    uint32_t capacity;
    if (size < SHEETS_FUZZ_HEAD) return 0;
    text = (core_str_t){(const char *)data + SHEETS_FUZZ_HEAD, size - SHEETS_FUZZ_HEAD};
    capacity = data[6] == 0u ? ROWS_TAIL_MAX : (uint32_t)data[6] * 16u + data[7];
    fuzz_post = (posting_columns_show){.item = fuzz_item(data, text), .prices = text, .button = text, .text = text, .state_says = text,
                                       .starts = data[3], .ends = data[4], .day = data[4], .has_day = data[5] >> 4u & 1u,
                                       .unread = (uint32_t)data[1] | (uint32_t)data[2] << 8u};
    fuzz_waiting = (posting_columns_waiting){.item = fuzz_post.item, .beginning = text};
    fuzz_check(&post, &posting_sheets_whole_table, capacity);
    fuzz_check(&waiting, &posting_sheets_list_table, capacity);
    return 0;
}
