#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    SAID_TEST_TAIL_ROOM = 65488,
    SAID_TEST_JSON_ROOM = 65536,
    SAID_TEST_WORK_ROOM = 32768,
    SAID_TEST_ARENA_ROOM = 65536,
    SAID_TEST_SHEET_ROOM = 24576
};

static const uint64_t said_test_conn = 13835058055282163719u;
static const char said_test_hash_64[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static posting_content_state said_test_content;
static posting_page_show_work said_test_work;
static posting_page_show_room said_test_room;
static posting_page_show_input said_test_input;
static posting_parts said_test_parts;
static char said_test_sheet[SAID_TEST_SHEET_ROOM];
static char said_test_big[8200];
static char said_test_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char said_test_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char said_test_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char said_test_moment[POSTING_PAGE_MOMENT_BYTES];
static char said_test_lang[POSTING_PAGE_LANG_BYTES];
static posting_route_address said_test_picture;
static char said_test_prices[POSTING_PAGE_PRICES_MAX];
static char said_test_ticket[POSTING_PAGE_TICKET_BYTES];
static char said_test_pic_addr[POSTING_PAGE_PICTURES_MAX][POSTING_ROUTE_ADDRESS_BYTES];
static char said_test_place_chan[POSTING_PAGE_PLACES_MAX][POSTING_COLUMNS_CHANNEL_BYTES];
static char said_test_digits[ROWS_DIGITS_BYTES];
static unsigned char said_test_tail[SAID_TEST_TAIL_ROOM];
static char said_test_clean[SAID_TEST_WORK_ROOM];
static char said_test_json[SAID_TEST_JSON_ROOM];
static _Alignas(16) unsigned char said_test_arena_mem[SAID_TEST_ARENA_ROOM];
static json_writer_t said_test_writer;
static uint8_t said_test_post_id[EDITORIAL_ID_BYTES];
static uint8_t said_test_event_id[EDITORIAL_ID_BYTES];
static char said_test_long_text[8193];
static posting_page_show_place said_test_places[16];
static char said_test_long_url[513];
static posting_columns_show said_test_empty_show;
static posting_page_said_pub_span said_test_spans[16];
static char said_test_says_out[512];

static void said_test_make_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

static void said_test_reset(void) {
    memset(&said_test_content, 0, sizeof said_test_content);
    memset(&said_test_parts, 0, sizeof said_test_parts);
    memset(&said_test_work, 0, sizeof said_test_work);
    said_test_make_id(said_test_post_id, 0x10u, 1u);
    said_test_make_id(said_test_event_id, 0x20u, 1u);
    said_test_content.channels[0] = (posting_content_channel){
        .has_desc = 1u, .has_set = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API,
        .desc = {.channel = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API}};
    said_test_room = (posting_page_show_room){
        .wait = {.row_text = said_test_row_text, .row_text_cap = sizeof said_test_row_text,
                 .channel = said_test_channel, .channel_cap = sizeof said_test_channel,
                 .beginning = said_test_beginning, .beginning_cap = sizeof said_test_beginning,
                 .moment = said_test_moment, .moment_cap = sizeof said_test_moment,
                 .lang = said_test_lang, .picture = &said_test_picture, .parts = &said_test_parts},
        .prices = said_test_prices, .prices_cap = sizeof said_test_prices,
        .ticket = said_test_ticket, .ticket_cap = sizeof said_test_ticket,
        .pic_addr = said_test_pic_addr[0], .pic_addr_cap = sizeof said_test_pic_addr[0],
        .place_chan = said_test_place_chan[0], .place_chan_cap = sizeof said_test_place_chan[0],
        .work = &said_test_work};
    said_test_input = (posting_page_show_input){
        .base = {.content = &said_test_content, .event_id = said_test_event_id,
                 .title = core_str_from_cstr("Sample"), .channel_name = core_str_from_cstr("news"),
                 .text = core_str_from_cstr("Body"), .event_start_utc = 1800864000,
                 .has_post_id = 1u, .channel = 1u, .can_approve = 1u},
        .revision = 1u, .post_state = EDITORIAL_POST_DRAFT, .has_event = 1u, .has_day = 1u,
        .day = 20844, .event_end_utc = 1800871200};
    memcpy(said_test_input.base.item_id, said_test_post_id, EDITORIAL_ID_BYTES);
    memcpy(said_test_input.base.post_id, said_test_post_id, EDITORIAL_ID_BYTES);
}

static core_str_t said_test_clean_fn(void *ctx, uint8_t kind, core_str_t text) {
    (void)ctx;
    (void)kind;
    return text;
}

static const json_value_t *said_test_render_sheet(ctest_t *test, const posting_view_buf *sheet,
                                                  core_arena_t *arena, rows_data *data) {
    posting_page_show_source src = {.input = &said_test_input, .sheet = sheet, .room = &said_test_room};
    rows_reply reply = {.fill_data = posting_page_fill_show, .subject = &src,
                        .table = &posting_columns_show_table};
    call_reply fixed = {0};
    rows_place place = {0};
    rows_words words = {.place = said_test_clean, .capacity = sizeof said_test_clean,
                        .shown = said_test_clean_fn, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    const json_value_t *root = NULL;
    uint32_t bytes = rows_prepare(&reply, said_test_conn, &fixed);
    CHECK_EQ_U64(test, fixed.overflow, 0u);
    CHECK(test, bytes > 0u && bytes <= sizeof said_test_tail);
    rows_fill_asked(&reply, &fixed, said_test_tail);
    CHECK(test, rows_data_open(data, said_test_tail, bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(data, &place));
    CHECK(test, core_buf_init(&out, said_test_json, sizeof said_test_json));
    CHECK(test, json_w_init(&said_test_writer, &out));
    CHECK(test, rows_data_write(data, place, &words, &said_test_writer));
    core_arena_init(arena, said_test_arena_mem, sizeof said_test_arena_mem);
    CHECK_EQ_I64(test, json_parse(arena, core_buf_str(&out), NULL, &root, NULL), JSON_OK);
    return root;
}

static void said_test_append_hash_part(posting_view_buf *sheet) {
    posting_view_buf_part_cstr(sheet, POSTING_PART_HASH, "content_hash: ", said_test_hash_64);
    posting_lines_put_row_end(sheet);
}

static void said_test_check_note(ctest_t *test, const json_value_t *note, const char *want_id, const char *want_text) {
    core_str_t got = {NULL, 0u};
    CHECK(test, json_get_str(json_obj_get(note, core_str_from_cstr("id")), &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, want_id, strlen(want_id));
    CHECK(test, json_get_str(json_obj_get(note, core_str_from_cstr("text")), &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, want_text, strlen(want_text));
}

static void t_said_unknown_and_duplicates(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    const json_value_t *notes;
    said_test_reset();
    said_test_append_hash_part(&sheet);
    posting_view_buf_cstr(&sheet, "surprise: the roof is open\n");
    posting_view_buf_cstr(&sheet, "surprise: the roof is open\n");
    posting_view_buf_cstr(&sheet, "text: none\n");
    posting_view_buf_cstr(&sheet, "after_text: ignored\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    notes = json_obj_get(root, core_str_from_cstr("notes"));
    CHECK_EQ_U64(test, json_len(notes), 2u);
    said_test_check_note(test, json_at(notes, 0u), "other", "surprise: the roof is open");
    said_test_check_note(test, json_at(notes, 1u), "other_2", "surprise: the roof is open");
    CHECK_EQ_STR(test, rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"),
                                      said_test_digits).ptr != NULL ? "ok" : "no", "ok");
    CHECK_EQ_MEM(test, rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"),
                                      said_test_digits).ptr, 1u, "0", 1u);
}

static void t_said_marked_part_mismatch(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    const json_value_t *notes;
    said_test_reset();
    said_test_append_hash_part(&sheet);
    posting_view_buf_cstr(&sheet, "button: https://venue.example.test/two\n");
    posting_view_buf_cstr(&sheet, "state: draft\n");
    posting_view_buf_cstr(&sheet, "text: none\n");
    said_test_parts.spans[POSTING_PART_BUTTON] = (posting_part_span){
        .start = (uint32_t)sheet.used, .end = (uint32_t)(sheet.used + 30u)};
    posting_view_buf_cstr(&sheet, "https://venue.example.test/one");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    notes = json_obj_get(root, core_str_from_cstr("notes"));
    CHECK_EQ_U64(test, json_len(notes), 2u);
    said_test_check_note(test, json_at(notes, 0u), "button", "button: https://venue.example.test/two");
    said_test_check_note(test, json_at(notes, 1u), "state", "state: draft");
}

static void t_said_count_0_1(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    said_test_reset();
    said_test_append_hash_part(&sheet);
    posting_view_buf_cstr(&sheet, "text: none\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    CHECK(test, json_obj_get(root, core_str_from_cstr("notes")) == NULL ||
                    json_len(json_obj_get(root, core_str_from_cstr("notes"))) == 0u);
    said_test_reset();
    sheet.used = 0u;
    sheet.overflow = false;
    said_test_append_hash_part(&sheet);
    posting_view_buf_cstr(&sheet, "week: one\ntext: none\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("notes"))), 1u);
}

static void said_test_fill_weeks(posting_view_buf *sheet, uint32_t count) {
    said_test_reset();
    sheet->used = 0u;
    sheet->overflow = false;
    said_test_append_hash_part(sheet);
    for (uint32_t idx = 0u; idx < count; idx++) {
        posting_view_buf_cstr(sheet, "week: line\n");
    }
    posting_view_buf_cstr(sheet, "text: none\n");
}

static void t_said_count_40_41(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    core_str_t unread;
    core_str_t approve;
    said_test_fill_weeks(&sheet, 40u);
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("notes"))), 40u);
    unread = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"), said_test_digits);
    CHECK_EQ_MEM(test, unread.ptr, unread.len, "0", 1u);
    said_test_fill_weeks(&sheet, 41u);
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("notes"))), 40u);
    unread = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"), said_test_digits);
    CHECK_EQ_MEM(test, unread.ptr, unread.len, "2048", 4u);
    approve = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("can_approve"), said_test_digits);
    CHECK_EQ_MEM(test, approve.ptr, approve.len, "0", 1u);
}

static void t_said_cont_empty_and_no_text(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    const json_value_t *notes;
    said_test_reset();
    posting_view_buf_cstr(&sheet, "| leading line\n");
    said_test_append_hash_part(&sheet);
    posting_view_buf_cstr(&sheet, "new_text (kept):\n| week: x\n| text:\n| | piped\n");
    posting_view_buf_cstr(&sheet, "tail_no_text_marker: still here");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    notes = json_obj_get(root, core_str_from_cstr("notes"));
    CHECK_EQ_U64(test, json_len(notes), 3u);
    said_test_check_note(test, json_at(notes, 0u), "other", "| leading line");
    said_test_check_note(test, json_at(notes, 1u), "new_text",
                         "new_text (kept):\n| week: x\n| text:\n| | piped");
    said_test_check_note(test, json_at(notes, 2u), "other_2", "tail_no_text_marker: still here");
    posting_page_said_context empty_ctx = {.show = &said_test_empty_show};
    posting_page_said_out empty_out = {.notes = said_test_work.notes,
                                       .note_ids = said_test_work.note_ids[0],
                                       .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES,
                                       .note_cap = POSTING_PAGE_NOTES_MAX};
    sheet = (posting_view_buf){.data = said_test_sheet, .cap = sizeof said_test_sheet, .used = 0u};
    posting_page_said_walk(&sheet, &empty_ctx, &empty_out);
    CHECK_EQ_U64(test, empty_out.note_count, 0u);
    CHECK_EQ_U64(test, empty_out.overflow, 0u);
}

static void t_said_sentence_8192(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    const json_value_t *notes;
    core_str_t got = {NULL, 0u};
    said_test_reset();
    said_test_append_hash_part(&sheet);
    memcpy(said_test_big, "week: ", 6u);
    memset(said_test_big + 6u, 'a', 8186u);
    posting_view_buf_raw(&sheet, said_test_big, 8192u);
    posting_view_buf_cstr(&sheet, "\ntext: none\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    notes = json_obj_get(root, core_str_from_cstr("notes"));
    CHECK_EQ_U64(test, json_len(notes), 1u);
    CHECK(test, json_get_str(json_obj_get(json_at(notes, 0u), core_str_from_cstr("text")), &got));
    CHECK_EQ_U64(test, got.len, 8192u);
}

static void said_test_fill_big_weeks(posting_view_buf *sheet, uint32_t count) {
    sheet->used = 0u;
    sheet->overflow = false;
    said_test_append_hash_part(sheet);
    for (uint32_t idx = 0u; idx < count; idx++) {
        posting_view_buf_raw(sheet, said_test_big, 8192u);
        posting_view_buf_raw(sheet, "\n", 1u);
    }
}

static void t_said_nearly_full_reply(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    core_str_t unread;
    core_str_t approve;
    said_test_reset();
    memset(said_test_long_text, 'b', 8192u);
    memset(said_test_big, 'z', 8192u);
    memcpy(said_test_big, "week: ", 6u);
    said_test_input.base.text = (core_str_t){said_test_long_text, 8192u};
    said_test_fill_big_weeks(&sheet, 2u);
    posting_view_buf_cstr(&sheet, "text: none\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("notes"))), 2u);
    said_test_fill_big_weeks(&sheet, 3u);
    CHECK(test, sheet.overflow);
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    unread = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"), said_test_digits);
    CHECK(test, unread.ptr != NULL && unread.len > 0u && !(unread.len == 1u && unread.ptr[0] == '0'));
    approve = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("can_approve"), said_test_digits);
    CHECK_EQ_MEM(test, approve.ptr, approve.len, "0", 1u);
}

static void said_test_check_pub_line(ctest_t *test) {
    posting_page_said_buf out = {.data = said_test_says_out, .cap = sizeof said_test_says_out};
    static const char prefix[] =
        "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0 "
        "note=not yet seen online, look there address=";
    core_str_t addr = core_str_from_cstr("https://post.example.test/1");
    char line[256];
    memcpy(line, prefix, sizeof prefix - 1u);
    memcpy(line + sizeof prefix - 1u, addr.ptr, addr.len);
    CHECK(test, posting_page_said_place_says((core_str_t){line, sizeof prefix - 1u + addr.len}, addr, &out));
    CHECK_EQ_MEM(test, out.data, out.used, "live, not yet seen online, look there", 37u);
}

static void t_said_place_says_and_no_event(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    said_test_check_pub_line(test);
    said_test_reset();
    posting_approval_mark_no_event(said_test_event_id);
    said_test_input.has_event = 0u;
    said_test_append_hash_part(&sheet);
    posting_view_buf_cstr(&sheet, "week: cancelled\ntext: none\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    CHECK_EQ_MEM(test, rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"),
                                      said_test_digits).ptr, 1u, "0", 1u);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("notes"))), 2u);
    said_test_check_note(test, json_at(json_obj_get(root, core_str_from_cstr("notes")), 0u),
                         "week", "week: cancelled");
    said_test_check_note(test, json_at(json_obj_get(root, core_str_from_cstr("notes")), 1u),
                         "no_event", "no event: this post was made without one");
}

static void t_said_hostile_shapes(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    posting_page_said_out out = {.notes = said_test_work.notes, .note_ids = said_test_work.note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES, .note_cap = POSTING_PAGE_NOTES_MAX};
    posting_page_said_context ctx = {.show = &said_test_empty_show};
    memset(said_test_sheet, '|', 8192u);
    sheet.used = 8192u;
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 1u);
    memset(said_test_sheet, '\n', 8192u);
    sheet.used = 8192u;
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 0u);
    memcpy(said_test_sheet, "pub ", 4u);
    for (size_t offset = 4u; offset + 4u <= 8192u; offset += 4u) {
        memcpy(said_test_sheet + offset, "pub ", 4u);
    }
    sheet.used = 8192u;
    CHECK_EQ_U64(test, posting_page_said_index_pubs(&sheet, said_test_spans, 16u), 0u);
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 1u);
}

static void t_said_places_keep_notes(ctest_t *test) {
    posting_view_buf sheet = {.data = said_test_sheet, .cap = sizeof said_test_sheet, .parts = &said_test_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *root;
    core_str_t unread;
    said_test_reset();
    memset(said_test_long_url, 'u', 512u);
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        said_test_places[idx] = (posting_page_show_place){
            .channel_name = core_str_from_cstr("news"), .address = {said_test_long_url, 512u},
            .since = 1800000000, .version = idx + 1u, .channel = 1u, .pub_state = 3u};
        said_test_make_id(said_test_places[idx].pub_id, 0x30u, idx + 1u);
    }
    said_test_input.places = said_test_places;
    said_test_input.place_count = 16u;
    said_test_input.place_total = 17u;
    said_test_append_hash_part(&sheet);
    memcpy(said_test_big, "week: ", 6u);
    memset(said_test_big + 6u, 'w', 544u);
    for (uint32_t idx = 0u; idx < 40u; idx++) {
        posting_view_buf_raw(&sheet, said_test_big, 550u);
        posting_view_buf_raw(&sheet, "\n", 1u);
    }
    posting_view_buf_cstr(&sheet, "text: none\n");
    root = said_test_render_sheet(test, &sheet, &arena, &data);
    unread = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"), said_test_digits);
    CHECK_EQ_MEM(test, unread.ptr, unread.len, "0", 1u);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("notes"))), 40u);
}

static const char *const said_test_pub_lines[10] = {
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=1",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0 note=not yet seen online, look there",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0 note=in review by Google, not yet seen online",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=withdrawn follow=withdrawn",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=gone, the message is no longer on the channel",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=failed, remote refused id=0123456789abcdef0123456789abcdef",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=waits_person action=manual_posted",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=1 superseded=1",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=unknown action=none superseded=1",
};
static const char *const said_test_pub_words[10] = {
    "live, seen online",
    "live, no look has seen it online",
    "live, not yet seen online, look there",
    "live, in review by Google, not yet seen online",
    "withdrawn",
    "gone, the message is no longer on the channel",
    "failed, remote refused id ",
    "waits person, next manual posted",
    "live, seen online, superseded",
    "unknown, superseded",
};

static void t_said_place_says_all_forms(ctest_t *test) {
    for (size_t idx = 0u; idx < 10u; idx++) {
        posting_page_said_buf out = {.data = said_test_says_out, .cap = sizeof said_test_says_out};
        CHECK(test, posting_page_said_place_says(core_str_from_cstr(said_test_pub_lines[idx]), (core_str_t){NULL, 0u}, &out));
        CHECK_EQ_MEM(test, out.data, out.used, said_test_pub_words[idx], strlen(said_test_pub_words[idx]));
        for (size_t pos = 0u; pos < out.used; pos++) {
            CHECK(test, out.data[pos] != '=');
        }
    }
}

CTEST_SUITE("posting_page_said",
            {"unknown_and_duplicates", t_said_unknown_and_duplicates},
            {"marked_part_mismatch", t_said_marked_part_mismatch},
            {"count_0_1", t_said_count_0_1},
            {"count_40_41", t_said_count_40_41},
            {"cont_empty_and_no_text", t_said_cont_empty_and_no_text},
            {"sentence_8192", t_said_sentence_8192},
            {"nearly_full_reply", t_said_nearly_full_reply},
            {"places_keep_notes", t_said_places_keep_notes},
            {"place_says_and_no_event", t_said_place_says_and_no_event},
            {"place_says_all_forms", t_said_place_says_all_forms},
            {"hostile_shapes", t_said_hostile_shapes})
