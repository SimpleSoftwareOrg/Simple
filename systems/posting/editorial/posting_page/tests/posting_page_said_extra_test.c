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

enum {
    SAID_EXTRA_TAIL_ROOM = 65488,
    SAID_EXTRA_JSON_ROOM = 131072,
    SAID_EXTRA_WORK_ROOM = 65536,
    SAID_EXTRA_ARENA_ROOM = 131072,
    SAID_EXTRA_SHEET_ROOM = 81920,
    SAID_EXTRA_NOTE_COUNT = 10,
    SAID_EXTRA_PUB_COUNT = 16
};

static const uint64_t said_extra_conn = 13835058055282163719u;
static const char said_extra_hash_64[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char said_extra_hex_digits[] = "0123456789abcdef";

static posting_content_state said_extra_content;
static posting_page_show_work said_extra_work;
static posting_page_show_room said_extra_room;
static posting_page_show_input said_extra_input;
static posting_parts said_extra_parts;
static char said_extra_sheet[SAID_EXTRA_SHEET_ROOM];
static char said_extra_big[8200];
static char said_extra_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char said_extra_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char said_extra_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char said_extra_moment[POSTING_PAGE_MOMENT_BYTES];
static char said_extra_lang[POSTING_PAGE_LANG_BYTES];
static posting_route_address said_extra_picture;
static char said_extra_prices[POSTING_PAGE_PRICES_MAX];
static char said_extra_ticket[POSTING_PAGE_TICKET_BYTES];
static char said_extra_pic_addr[POSTING_PAGE_PICTURES_MAX][POSTING_ROUTE_ADDRESS_BYTES];
static char said_extra_place_chan[POSTING_PAGE_PLACES_MAX][POSTING_COLUMNS_CHANNEL_BYTES];
static char said_extra_digits[ROWS_DIGITS_BYTES];
static unsigned char said_extra_tail[SAID_EXTRA_TAIL_ROOM];
static char said_extra_clean[SAID_EXTRA_WORK_ROOM];
static char said_extra_json[SAID_EXTRA_JSON_ROOM];
static _Alignas(16) unsigned char said_extra_arena_mem[SAID_EXTRA_ARENA_ROOM];
static json_writer_t said_extra_writer;
static uint8_t said_extra_post_id[EDITORIAL_ID_BYTES];
static uint8_t said_extra_event_id[EDITORIAL_ID_BYTES];
static char said_extra_long_text[8193];
static posting_page_show_place said_extra_places[SAID_EXTRA_PUB_COUNT];
static char said_extra_long_url[513];
static posting_columns_show said_extra_empty_show;
static char said_extra_name_buf[64];

static void said_extra_make_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

static void said_extra_put_hex(posting_view_buf *sheet, const uint8_t raw[EDITORIAL_ID_BYTES]) {
    char hex[32];
    for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        hex[idx * 2u] = said_extra_hex_digits[raw[idx] >> 4u];
        hex[idx * 2u + 1u] = said_extra_hex_digits[raw[idx] & 0x0Fu];
    }
    posting_view_buf_raw(sheet, hex, sizeof hex);
}

static void said_extra_reset(void) {
    memset(&said_extra_content, 0, sizeof said_extra_content);
    memset(&said_extra_parts, 0, sizeof said_extra_parts);
    memset(&said_extra_work, 0, sizeof said_extra_work);
    said_extra_make_id(said_extra_post_id, 0x10u, 1u);
    said_extra_make_id(said_extra_event_id, 0x20u, 1u);
    said_extra_content.channels[0] = (posting_content_channel){
        .has_desc = 1u, .has_set = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API,
        .desc = {.channel = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API}};
    said_extra_room = (posting_page_show_room){
        .wait = {.row_text = said_extra_row_text, .row_text_cap = sizeof said_extra_row_text,
                 .channel = said_extra_channel, .channel_cap = sizeof said_extra_channel,
                 .beginning = said_extra_beginning, .beginning_cap = sizeof said_extra_beginning,
                 .moment = said_extra_moment, .moment_cap = sizeof said_extra_moment,
                 .lang = said_extra_lang, .picture = &said_extra_picture, .parts = &said_extra_parts},
        .prices = said_extra_prices, .prices_cap = sizeof said_extra_prices,
        .ticket = said_extra_ticket, .ticket_cap = sizeof said_extra_ticket,
        .pic_addr = said_extra_pic_addr[0], .pic_addr_cap = sizeof said_extra_pic_addr[0],
        .place_chan = said_extra_place_chan[0], .place_chan_cap = sizeof said_extra_place_chan[0],
        .work = &said_extra_work};
    said_extra_input = (posting_page_show_input){
        .base = {.content = &said_extra_content, .event_id = said_extra_event_id,
                 .title = core_str_from_cstr("Sample"), .channel_name = core_str_from_cstr("news"),
                 .text = core_str_from_cstr("Body"), .event_start_utc = 1800864000,
                 .has_post_id = 1u, .channel = 1u, .can_approve = 1u},
        .revision = 1u, .post_state = EDITORIAL_POST_DRAFT, .has_event = 1u, .has_day = 1u,
        .day = 20844, .event_end_utc = 1800871200};
    memcpy(said_extra_input.base.item_id, said_extra_post_id, EDITORIAL_ID_BYTES);
    memcpy(said_extra_input.base.post_id, said_extra_post_id, EDITORIAL_ID_BYTES);
}

static core_str_t said_extra_clean_fn(void *ctx, uint8_t kind, core_str_t text) {
    (void)ctx;
    (void)kind;
    return text;
}

static const json_value_t *said_extra_render(ctest_t *test, const posting_view_buf *sheet,
                                             core_arena_t *arena, rows_data *data) {
    posting_page_show_source src = {.input = &said_extra_input, .sheet = sheet, .room = &said_extra_room};
    rows_reply reply = {.fill_data = posting_page_fill_show, .subject = &src,
                        .table = &posting_columns_show_table};
    call_reply fixed = {0};
    rows_place place = {0};
    rows_words words = {.place = said_extra_clean, .capacity = sizeof said_extra_clean,
                        .shown = said_extra_clean_fn, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    const json_value_t *root = NULL;
    uint32_t bytes = rows_prepare(&reply, said_extra_conn, &fixed);
    CHECK_EQ_U64(test, fixed.overflow, 0u);
    CHECK(test, bytes > 0u && bytes <= sizeof said_extra_tail);
    rows_fill_asked(&reply, &fixed, said_extra_tail);
    CHECK(test, rows_data_open(data, said_extra_tail, bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(data, &place));
    CHECK(test, core_buf_init(&out, said_extra_json, sizeof said_extra_json));
    CHECK(test, json_w_init(&said_extra_writer, &out));
    CHECK(test, rows_data_write(data, place, &words, &said_extra_writer));
    core_arena_init(arena, said_extra_arena_mem, sizeof said_extra_arena_mem);
    CHECK_EQ_I64(test, json_parse(arena, core_buf_str(&out), NULL, &root, NULL), JSON_OK);
    return root;
}

static void t_said_extra_walk_missing_args(ctest_t *test) {
    posting_page_said_out out = {.notes = said_extra_work.notes,
                                 .note_ids = said_extra_work.note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES,
                                 .note_cap = POSTING_PAGE_NOTES_MAX};
    posting_view_buf null_data = {.data = NULL, .cap = 16u, .used = 0u};
    posting_view_buf ok_sheet = {.data = said_extra_sheet, .cap = sizeof said_extra_sheet, .used = 0u};
    posting_page_said_context null_show = {.show = NULL};
    posting_page_said_context ok_ctx = {.show = &said_extra_empty_show};
    posting_page_said_walk(NULL, &ok_ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&null_data, &ok_ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&ok_sheet, NULL, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&ok_sheet, &null_show, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&ok_sheet, &ok_ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 0u);
    CHECK_EQ_U64(test, out.note_count, 0u);
}

static void said_extra_check_chan_case(ctest_t *test, core_str_t cell_name, core_str_t sheet_name, bool want_note) {
    posting_view_buf sheet = {.data = said_extra_sheet, .cap = sizeof said_extra_sheet, .parts = &said_extra_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *notes;
    core_str_t got_id = {NULL, 0u};
    said_extra_reset();
    said_extra_input.base.channel_name = cell_name;
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "content_hash: ", said_extra_hash_64);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_cstr(&sheet, "channel_name: ");
    posting_view_buf_raw(&sheet, sheet_name.ptr, sheet_name.len);
    posting_view_buf_cstr(&sheet, "\ntext: none\n");
    notes = json_obj_get(said_extra_render(test, &sheet, &arena, &data), core_str_from_cstr("notes"));
    if (!want_note) {
        CHECK_EQ_U64(test, json_len(notes), 0u);
        return;
    }
    CHECK_EQ_U64(test, json_len(notes), 1u);
    CHECK(test, json_get_str(json_obj_get(json_at(notes, 0u), core_str_from_cstr("id")), &got_id));
    CHECK_EQ_MEM(test, got_id.ptr, got_id.len, "channel_name", 12u);
}

static void t_said_extra_channel_name_check(ctest_t *test) {
    memset(said_extra_name_buf, 'c', 33u);
    said_extra_check_chan_case(test, core_str_from_cstr("news"), core_str_from_cstr("news"), false);
    said_extra_check_chan_case(test, core_str_from_cstr("news"), core_str_from_cstr("News"), false);
    said_extra_check_chan_case(test, core_str_from_cstr("news"), core_str_from_cstr("other"), true);
    said_extra_check_chan_case(test, (core_str_t){said_extra_name_buf, 32u},
                               (core_str_t){said_extra_name_buf, 32u}, false);
    said_extra_check_chan_case(test, (core_str_t){said_extra_name_buf, 33u},
                               (core_str_t){said_extra_name_buf, 33u}, true);
    said_extra_check_chan_case(test, core_str_from_cstr("my_channel"),
                               core_str_from_cstr("my_channel"), false);
}

static void said_extra_fill_sweep_sheet(posting_view_buf *sheet, size_t total_notes) {
    size_t base_len = total_notes / SAID_EXTRA_NOTE_COUNT;
    size_t rem = total_notes % SAID_EXTRA_NOTE_COUNT;
    sheet->used = 0u;
    sheet->overflow = false;
    said_extra_parts = (posting_parts){0};
    posting_view_buf_part_cstr(sheet, POSTING_PART_HASH, "content_hash: ", said_extra_hash_64);
    posting_lines_put_row_end(sheet);
    for (uint32_t idx = 0u; idx < SAID_EXTRA_NOTE_COUNT; idx++) {
        size_t take = base_len + (idx < rem ? 1u : 0u);
        posting_view_buf_raw(sheet, said_extra_big, take);
        posting_view_buf_raw(sheet, "\n", 1u);
    }
    for (uint32_t idx = 0u; idx < SAID_EXTRA_PUB_COUNT; idx++) {
        posting_view_buf_cstr(sheet, "pub ");
        said_extra_put_hex(sheet, said_extra_places[idx].pub_id);
        posting_view_buf_cstr(sheet, " rev=");
        posting_view_buf_u64(sheet, (uint64_t)(idx + 1u));
        posting_view_buf_cstr(sheet, " ch=1 state=live confirmed=1 address=");
        posting_view_buf_raw(sheet, said_extra_long_url, 512u);
        posting_view_buf_raw(sheet, "\n", 1u);
    }
    posting_view_buf_cstr(sheet, "text: none\n");
}

static bool said_extra_note_has(const json_value_t *notes, core_str_t sentence) {
    size_t count = json_len(notes);
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t got = {NULL, 0u};
        if (json_get_str(json_obj_get(json_at(notes, idx), core_str_from_cstr("text")), &got) &&
            core_str_eq(got, sentence)) {
            return true;
        }
    }
    return false;
}

static void said_extra_check_sweep_weeks(ctest_t *test, const json_value_t *notes, const posting_view_buf *sheet) {
    size_t offset = 0u;
    while (offset < sheet->used) {
        size_t end = offset;
        core_str_t line;
        while (end < sheet->used && sheet->data[end] != '\n') {
            end += 1u;
        }
        line = (core_str_t){sheet->data + offset, end - offset};
        if (core_str_eq(line, core_str_from_cstr("text: none"))) {
            break;
        }
        if (line.len >= 6u && memcmp(line.ptr, "week: ", 6u) == 0) {
            CHECK(test, said_extra_note_has(notes, line));
        }
        offset = end < sheet->used ? end + 1u : end;
    }
}

static void said_extra_check_sweep_row(ctest_t *test, const json_value_t *root,
                                       const posting_view_buf *sheet, uint64_t unread) {
    const json_value_t *notes = json_obj_get(root, core_str_from_cstr("notes"));
    size_t place_count = json_len(json_obj_get(root, core_str_from_cstr("places")));
    if (place_count < SAID_EXTRA_PUB_COUNT) {
        CHECK(test, (unread & 2048u) != 0u);
    }
    if ((unread & 2048u) != 0u) {
        return;
    }
    CHECK_EQ_U64(test, place_count, SAID_EXTRA_PUB_COUNT);
    said_extra_check_sweep_weeks(test, notes, sheet);
}

static uint64_t said_extra_parse_u64(core_str_t text) {
    uint64_t val = 0u;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        if (byte < '0' || byte > '9') return 0u;
        val = val * 10u + (uint64_t)(byte - '0');
    }
    return val;
}

static void said_extra_seed_sweep(void) {
    said_extra_reset();
    memset(said_extra_long_text, 't', 8192u);
    memset(said_extra_long_url, 'u', 512u);
    memset(said_extra_big, 'w', 6000u);
    memcpy(said_extra_big, "week: ", 6u);
    memset(said_extra_name_buf, 'n', 32u);
    said_extra_input.base.text = (core_str_t){said_extra_long_text, 8192u};
    for (uint32_t idx = 0u; idx < SAID_EXTRA_PUB_COUNT; idx++) {
        said_extra_places[idx] = (posting_page_show_place){
            .channel_name = {said_extra_name_buf, 32u}, .address = {said_extra_long_url, 512u},
            .since = 1800000000, .version = idx + 1u, .channel = 1u, .pub_state = 3u};
        said_extra_make_id(said_extra_places[idx].pub_id, 0x30u, idx + 1u);
    }
    said_extra_input.places = said_extra_places;
    said_extra_input.place_count = SAID_EXTRA_PUB_COUNT;
    said_extra_input.place_total = SAID_EXTRA_PUB_COUNT;
}

static void t_said_extra_places_fit_sweep(ctest_t *test) {
    posting_view_buf sheet = {.data = said_extra_sheet, .cap = sizeof said_extra_sheet, .parts = &said_extra_parts};
    uint32_t seen_counts = 0u;
    said_extra_seed_sweep();
    for (size_t total_notes = 46000u; total_notes <= 58500u; total_notes += 37u) {
        rows_data data;
        core_arena_t arena;
        const json_value_t *root;
        uint64_t unread;
        size_t place_count;
        said_extra_fill_sweep_sheet(&sheet, total_notes);
        CHECK(test, !sheet.overflow);
        root = said_extra_render(test, &sheet, &arena, &data);
        unread = said_extra_parse_u64(rows_data_text(&data, (rows_place){0u, data.bytes},
                                                     core_str_from_cstr("unread"), said_extra_digits));
        place_count = json_len(json_obj_get(root, core_str_from_cstr("places")));
        seen_counts |= (1u << (uint32_t)place_count);
        said_extra_check_sweep_row(test, root, &sheet, unread);
    }
    CHECK_EQ_U64(test, seen_counts, 0x1FFFFu);
}

static void t_said_extra_unreachable_rules(ctest_t *test) {
    static const char line[] =
        "no room: the server's list of posts is full and does not hold this one.";
    posting_view_buf sheet = {.data = said_extra_sheet, .cap = sizeof said_extra_sheet, .parts = &said_extra_parts};
    rows_data data;
    core_arena_t arena;
    const json_value_t *notes;
    core_str_t got = {NULL, 0u};
    said_extra_reset();
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "content_hash: ", said_extra_hash_64);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_cstr(&sheet, line);
    posting_view_buf_cstr(&sheet, "\ntext: none\n");
    notes = json_obj_get(said_extra_render(test, &sheet, &arena, &data), core_str_from_cstr("notes"));
    CHECK_EQ_U64(test, json_len(notes), 1u);
    CHECK(test, json_get_str(json_obj_get(json_at(notes, 0u), core_str_from_cstr("id")), &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, "no_room", 7u);
    CHECK(test, json_get_str(json_obj_get(json_at(notes, 0u), core_str_from_cstr("text")), &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, line, sizeof line - 1u);
}

CTEST_SUITE("posting_page_said_extra",
            {"walk_missing_args", t_said_extra_walk_missing_args},
            {"channel_name_check", t_said_extra_channel_name_check},
            {"places_fit_sweep", t_said_extra_places_fit_sweep},
            {"unreachable_rules", t_said_extra_unreachable_rules})
