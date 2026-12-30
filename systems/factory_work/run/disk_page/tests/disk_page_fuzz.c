#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/factory_work/run/disk_page/disk_page.h"

enum { DPF_FREE_KIND = 0, DPF_SIZE_KIND = 1, DPF_SAME_KIND = 2 };

static disk_book dpf_book;
static char dpf_json_room[32768];
static char dpf_words_room[DISK_PAGE_WORDS];
static char dpf_btn_room[DISK_PAGE_BUTTON_BYTES + 4];
static unsigned char dpf_arena_room[131072];

static void dpf_require(bool holds) {
    if (!holds) abort();
}

static size_t dpf_take_record(const uint8_t *data, size_t size, size_t pos, int64_t time_us) {
    uint8_t kind = data[pos] % 3u;
    size_t avail = size - pos - 1u;
    size_t body = avail > 128u ? 128u : avail;
    ev_head head;
    ev_bytes payload;
    if (body > 0u) body = data[pos] % (body + 1u);
    head = (ev_head){.time_us = time_us, .len = body & UINT32_MAX};
    payload = (ev_bytes){.bytes = data + pos + 1u, .len = body & UINT32_MAX};
    if (kind == DPF_FREE_KIND) disk_book_on_free(&dpf_book, &head, payload);
    else if (kind == DPF_SIZE_KIND) disk_book_on_size(&dpf_book, &head, payload);
    else disk_book_on_same(&dpf_book, &head, payload);
    return pos + 1u + body;
}

static size_t dpf_check_str(const json_value_t *val) {
    core_str_t text = {0};
    dpf_require(json_type(val) == JSON_STRING);
    dpf_require(json_get_str(val, &text));
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        dpf_require(byte >= 0x20u && byte <= 0x7Eu);
    }
    return text.len;
}

static core_str_t dpf_id_of(const json_value_t *row) {
    core_str_t text = {0};
    dpf_require(json_type(row) == JSON_OBJECT);
    dpf_require(json_get_str(json_obj_get(row, core_str_from_cstr("id")), &text));
    dpf_require(text.len > 0u);
    return text;
}

static size_t dpf_check_row(const json_value_t *list, size_t item) {
    const json_value_t *row = json_at(list, item);
    core_str_t text = dpf_id_of(row);
    size_t total = 0;
    for (size_t before = 0u; before < item; before++) dpf_require(!core_str_eq(text, dpf_id_of(json_at(list, before))));
    for (size_t fld = 0u; fld < json_len(row); fld++) total += dpf_check_str(json_at(row, fld));
    return total - text.len;
}

static size_t dpf_check_value(const json_value_t *root) {
    size_t total = 0;
    dpf_require(json_type(root) == JSON_OBJECT);
    for (size_t outer = 0u; outer < json_len(root); outer++) {
        const json_value_t *member = json_at(root, outer);
        if (json_type(member) == JSON_STRING) {
            total += dpf_check_str(member);
            continue;
        }
        dpf_require(json_type(member) == JSON_ARRAY);
        for (size_t row_idx = 0u; row_idx < json_len(member); row_idx++) {
            total += dpf_check_row(member, row_idx);
        }
    }
    return total;
}

static void dpf_check_page(const disk_words_view *view) {
    core_buf_t json_buf;
    core_buf_t words_buf;
    core_buf_t btn_buf;
    core_arena_t arena;
    json_writer_t writer;
    const json_value_t *root = NULL;
    size_t err_off = 0;
    dpf_require(core_buf_init(&json_buf, dpf_json_room, sizeof dpf_json_room));
    dpf_require(core_buf_init(&words_buf, dpf_words_room, sizeof dpf_words_room));
    dpf_require(core_buf_init(&btn_buf, dpf_btn_room, sizeof dpf_btn_room));
    dpf_require(core_arena_init(&arena, dpf_arena_room, sizeof dpf_arena_room));
    dpf_require(json_w_init(&writer, &json_buf));
    disk_page_put(&writer, view, &words_buf);
    dpf_require(json_w_done(&writer));
    dpf_require(!core_buf_overflow(&words_buf));
    dpf_require(json_parse(&arena, core_buf_str(&json_buf), NULL, (json_output_t){&root, &err_off}) == JSON_OK);
    dpf_require(dpf_check_value(root) <= DISK_PAGE_BYTES);
    (void)disk_page_free(&btn_buf, view);
    dpf_require(!core_buf_overflow(&btn_buf));
    dpf_require(core_buf_len(&btn_buf) <= DISK_PAGE_BUTTON_BYTES);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    int64_t now_us = INT64_C(1700000000000000);
    disk_words_view view = {.book = &dpf_book, .now_us = now_us};
    disk_book_init(&dpf_book);
    if (size >= 4u) {
        view.watch = data[0];
        view.failures = data[1];
        view.looking = data[2];
        view.last_read_us = now_us - (int64_t)data[3] * INT64_C(60000000);
        pos = 4u;
    }
    while (pos < size) {
        pos = dpf_take_record(data, size, pos, now_us - (int64_t)(size - pos) * INT64_C(1000000));
    }
    dpf_check_page(&view);
    return 0;
}
