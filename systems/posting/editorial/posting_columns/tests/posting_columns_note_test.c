#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

enum {
    NOTE_TEST_TAIL_ROOM = 65488,
    NOTE_TEST_JSON_ROOM = 65536,
    NOTE_TEST_WORK_ROOM = 16384,
    NOTE_TEST_ARENA_ROOM = 65536
};

static const uint64_t note_test_conn = 13835058055282163719u;
static const char note_test_hash_64[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static unsigned char note_test_tail[NOTE_TEST_TAIL_ROOM];
static char note_test_work[NOTE_TEST_WORK_ROOM];
static char note_test_json[NOTE_TEST_JSON_ROOM];
static unsigned char note_test_arena_mem[NOTE_TEST_ARENA_ROOM];
static posting_columns_show note_test_show;
static posting_columns_place note_test_place;
static json_writer_t note_test_writer;

typedef struct note_test_case {
    const posting_columns_note *note;
    const posting_columns_place *place;
} note_test_case;

static core_str_t note_test_clean(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void note_test_fill(rows *builder, const void *subject) {
    const note_test_case *item = subject;
    posting_columns_put_show(builder, &note_test_show);
    if (item->note != NULL) {
        posting_columns_put_note(builder, item->note);
    }
    if (item->place != NULL) {
        posting_columns_put_place(builder, item->place);
    }
}

static const json_value_t *note_test_render(ctest_t *test, const note_test_case *item, core_arena_t *arena) {
    rows_reply reply = {.fill_data = note_test_fill, .subject = item, .table = &posting_columns_show_table};
    call_reply fixed = {0};
    rows_data data;
    rows_place place = {0};
    core_buf_t out;
    const json_value_t *root = NULL;
    rows_words words = {.place = note_test_work, .capacity = sizeof note_test_work,
                        .shown = note_test_clean, .broken = core_str_from_cstr("?")};
    uint32_t bytes = rows_prepare(&reply, note_test_conn, &fixed);
    CHECK(test, bytes > 0u && bytes <= sizeof note_test_tail);
    rows_fill_asked(&reply, &fixed, note_test_tail);
    CHECK(test, rows_data_open(&data, note_test_tail, bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, core_buf_init(&out, note_test_json, sizeof note_test_json));
    CHECK(test, json_w_init(&note_test_writer, &out));
    CHECK(test, rows_data_write(&data, place, &words, &note_test_writer));
    (void)core_arena_init(arena, note_test_arena_mem, sizeof note_test_arena_mem);
    CHECK_EQ_I64(test, json_parse(arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}), JSON_OK);
    return root;
}

static void note_test_init_show(void) {
    note_test_show = (posting_columns_show){
        .hash = core_str_from_cstr(note_test_hash_64),
        .item = {.has_item_id = 1u, .can_approve = 1u}};
    note_test_show.item.item_id[0] = 0x10u;
    note_test_place = (posting_columns_place){
        .has_item_id = 1u, .version = 3u, .state = POSTING_COLUMNS_STATE_POSTED,
        .says = core_str_from_cstr("live, not yet seen online, look there")};
    note_test_place.item_id[0] = 0x70u;
}

static void t_note_and_empty(ctest_t *test) {
    posting_columns_note note = {.note_id = core_str_from_cstr("week"),
                                 .text = core_str_from_cstr("week: line\n| next")};
    posting_columns_note empty = {.text = core_str_from_cstr("ignored")};
    note_test_case first = {.note = &empty};
    note_test_case second = {.note = &note};
    core_arena_t arena;
    const json_value_t *notes;
    core_str_t val = {NULL, 0u};
    note_test_init_show();
    notes = json_obj_get(note_test_render(test, &first, &arena), core_str_from_cstr("notes"));
    CHECK(test, notes == NULL || json_len(notes) == 0u);
    notes = json_obj_get(note_test_render(test, &second, &arena), core_str_from_cstr("notes"));
    CHECK_EQ_U64(test, json_len(notes), 1u);
    CHECK(test, json_get_str(json_obj_get(json_at(notes, 0u), core_str_from_cstr("id")), &val));
    CHECK(test, core_str_eq(val, core_str_from_cstr("week")));
    CHECK(test, json_get_str(json_obj_get(json_at(notes, 0u), core_str_from_cstr("text")), &val));
    CHECK(test, core_str_eq(val, core_str_from_cstr("week: line\n| next")));
}

static void t_place_version_and_says(ctest_t *test) {
    note_test_case item = {.place = &note_test_place};
    core_arena_t arena;
    const json_value_t *place;
    core_str_t val = {NULL, 0u};
    int64_t version = 0;
    note_test_init_show();
    place = json_at(json_obj_get(note_test_render(test, &item, &arena), core_str_from_cstr("places")), 0u);
    CHECK(test, json_get_i64(json_obj_get(place, core_str_from_cstr("version")), &version));
    CHECK_EQ_I64(test, version, 3);
    CHECK(test, json_get_str(json_obj_get(place, core_str_from_cstr("says")), &val));
    CHECK(test, core_str_eq(val, core_str_from_cstr("live, not yet seen online, look there")));
}

CTEST_SUITE("posting_columns_note",
            {"note_and_empty", t_note_and_empty},
            {"place_version_and_says", t_place_version_and_says})
