#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

enum {
    POSTING_COLUMNS_TEXT_TEST_TAIL = 4096,
    POSTING_COLUMNS_TEXT_TEST_JSON = 8192,
    POSTING_COLUMNS_TEXT_TEST_ARENA = 16384
};

static const uint64_t posting_columns_text_test_conn = 13835058055282163719u;

static unsigned char posting_columns_text_test_tail[POSTING_COLUMNS_TEXT_TEST_TAIL];
static char posting_columns_text_test_work[2048];
static char posting_columns_text_test_json[POSTING_COLUMNS_TEXT_TEST_JSON];
static unsigned char posting_columns_text_test_arena_mem[POSTING_COLUMNS_TEXT_TEST_ARENA];
static char posting_columns_text_test_in[600];
static char posting_columns_text_test_out[600];
static char posting_columns_text_test_want[600];
typedef struct posting_columns_text_test_bundle {
    posting_columns_show show;
    posting_columns_picture picture;
    posting_columns_place place;
} posting_columns_text_test_bundle;

static posting_columns_show posting_columns_text_test_show;
static posting_columns_waiting posting_columns_text_test_waiting;
static posting_columns_text_test_bundle posting_columns_text_test_full;
static json_writer_t posting_columns_text_test_writer;

static void posting_columns_text_test_fill_show(rows *builder, const void *subject) {
    posting_columns_put_show(builder, subject);
}

static void posting_columns_text_test_fill_waiting(rows *builder, const void *subject) {
    posting_columns_put_waiting(builder, subject);
}

static void posting_columns_text_test_fill_full(rows *builder, const void *subject) {
    const posting_columns_text_test_bundle *bundle = subject;
    posting_columns_put_show(builder, &bundle->show);
    posting_columns_put_picture(builder, &bundle->picture);
    posting_columns_put_place(builder, &bundle->place);
}

static core_str_t posting_columns_text_test_clean(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void posting_columns_text_test_channel_basic(ctest_t *test) {
    char place[64];
    core_str_t got = posting_columns_channel_words(core_str_from_cstr("telegram_weekly"), 3u, place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("Telegram weekly")));
    got = posting_columns_channel_words(core_str_from_cstr(""), 3u, place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("Channel 3")));
    got = posting_columns_channel_words(core_str_from_cstr("---"), 3u, place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("Channel 3")));
    got = posting_columns_channel_words(core_str_from_cstr("a__b"), 3u, place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("A b")));
    got = posting_columns_channel_words(core_str_from_cstr("_x_"), 3u, place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("X")));
    got = posting_columns_channel_words(core_str_from_cstr("\x01\ta\n\x7F" "b\x02"), 3u, place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("A b")));
    got = posting_columns_channel_words(core_str_from_cstr("\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82"), 3u,
                                        place, sizeof place);
    CHECK(test, core_str_eq(got, core_str_from_cstr("\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82")));
    got = posting_columns_channel_words((core_str_t){"a\xFF" "b", 3u}, 3u, place, sizeof place);
    CHECK_EQ_MEM(test, got.ptr, got.len, "A\xFF" "b", 3u);
}

static void posting_columns_text_test_channel_bounds(ctest_t *test) {
    char place[40];
    char name[40];
    memset(name, 'a', 31u);
    name[31] = (char)0xD0;
    name[32] = (char)0x94;
    CHECK_EQ_U64(test, posting_columns_channel_words((core_str_t){name, 31u}, 3u, place, sizeof place).len, 31u);
    CHECK_EQ_U64(test, posting_columns_channel_words((core_str_t){name, 33u}, 3u, place, sizeof place).len, 31u);
    name[31] = 'b';
    name[32] = 'c';
    CHECK_EQ_U64(test, posting_columns_channel_words((core_str_t){name, 32u}, 3u, place, sizeof place).len, 32u);
    CHECK_EQ_U64(test, posting_columns_channel_words((core_str_t){name, 33u}, 3u, place, sizeof place).len, 32u);
    CHECK_EQ_U64(test, posting_columns_channel_words(core_str_from_cstr("abc"), 3u, NULL, 10u).len, 0u);
    memset(place, 'Z', sizeof place);
    CHECK_EQ_U64(test, posting_columns_channel_words(core_str_from_cstr("abc"), 3u, place, 0u).len, 0u);
    CHECK_EQ_U64(test, (unsigned char)place[0], 'Z');
    CHECK_EQ_U64(test, posting_columns_channel_words(core_str_from_cstr("abc"), 3u, place, 1u).len, 1u);
    CHECK_EQ_U64(test, (unsigned char)place[0], 'A');
    CHECK_EQ_U64(test, (unsigned char)place[1], 'Z');
    CHECK_EQ_U64(test, posting_columns_channel_words(core_str_from_cstr(""), 3u, place, 8u).len, 0u);
    CHECK_EQ_U64(test, posting_columns_channel_words(core_str_from_cstr(""), 3u, place, 9u).len, 9u);
}

static void posting_columns_text_test_beginning_lengths(ctest_t *test) {
    core_str_t got;
    memset(posting_columns_text_test_in, 'a', 121u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 119u},
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, posting_columns_text_test_in, 119u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 120u},
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, posting_columns_text_test_in, 120u);
    memset(posting_columns_text_test_want, 'a', 120u);
    memcpy(posting_columns_text_test_want + 120u, "\xE2\x80\xA6", 3u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 121u},
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, posting_columns_text_test_want, 123u);
}

static void posting_columns_text_test_beginning_spaces(ctest_t *test) {
    core_str_t got;
    got = posting_columns_beginning(core_str_from_cstr("   \n\t  "),
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_U64(test, got.len, 0u);
    memset(posting_columns_text_test_in, 'a', 125u);
    posting_columns_text_test_in[1] = ' ';
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 125u},
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, "a\xE2\x80\xA6", 4u);
    memset(posting_columns_text_test_in, 'a', 125u);
    posting_columns_text_test_in[59] = ' ';
    memset(posting_columns_text_test_want, 'a', 59u);
    memcpy(posting_columns_text_test_want + 59u, "\xE2\x80\xA6", 3u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 125u},
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, posting_columns_text_test_want, 62u);
    memset(posting_columns_text_test_in, 'a', 125u);
    posting_columns_text_test_in[119] = ' ';
    memset(posting_columns_text_test_want, 'a', 119u);
    memcpy(posting_columns_text_test_want + 119u, "\xE2\x80\xA6", 3u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 125u},
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, posting_columns_text_test_want, 122u);
}

static void posting_columns_text_test_beginning_small_room(ctest_t *test) {
    static const char *const wants[9] = {"", "a", "aa", "\xE2\x80\xA6", "a\xE2\x80\xA6", "aa\xE2\x80\xA6", "aaa\xE2\x80\xA6",
                                         "aaa \xE2\x80\xA6", "aaa b\xE2\x80\xA6"};
    char place[16];
    for (size_t room = 0; room < 9u; room++) {
        core_str_t got;
        memset(place, 'Z', sizeof place);
        got = posting_columns_beginning(core_str_from_cstr("aaa bbb ccc"), place, room);
        CHECK(test, core_str_eq(got, core_str_from_cstr(wants[room])));
        for (size_t index = room; index < sizeof place; index++) CHECK_EQ_U64(test, place[index], 'Z');
    }
}

static void posting_columns_text_test_beginning_utf8(ctest_t *test) {
    core_str_t got;
    for (size_t index = 0; index < 121u; index++) {
        posting_columns_text_test_in[index * 4u] = (char)0xF0;
        posting_columns_text_test_in[index * 4u + 1u] = (char)0x9F;
        posting_columns_text_test_in[index * 4u + 2u] = (char)0x98;
        posting_columns_text_test_in[index * 4u + 3u] = (char)0x80;
    }
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 480u},
                                    posting_columns_text_test_out, 483u);
    CHECK_EQ_U64(test, got.len, 480u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 484u},
                                    posting_columns_text_test_out, 483u);
    CHECK_EQ_U64(test, got.len, 483u);
    CHECK_EQ_MEM(test, got.ptr + 480u, 3u, "\xE2\x80\xA6", 3u);
    got = posting_columns_beginning((core_str_t){posting_columns_text_test_in, 480u},
                                    posting_columns_text_test_out, 10u);
    CHECK_EQ_U64(test, got.len, 7u);
    CHECK_EQ_MEM(test, got.ptr + 4u, 3u, "\xE2\x80\xA6", 3u);
    got = posting_columns_beginning(core_str_from_cstr("abc\xC3"),
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK_EQ_MEM(test, got.ptr, got.len, "abc", 3u);
    got = posting_columns_beginning(core_str_from_cstr("one\n\n  two\r\nthree"),
                                    posting_columns_text_test_out, sizeof posting_columns_text_test_out);
    CHECK(test, core_str_eq(got, core_str_from_cstr("one two three")));
}

static void posting_columns_text_test_init_hostile(void) {
    posting_columns_text_test_show = (posting_columns_show){
        .item = {
            .title = (core_str_t){"A\x01\"{\xC3" "B", 6u},
            .channel = (core_str_t){"Ch\x07\xFF" "X", 5u},
            .has_item_id = 1u,
            .has_post_id = 1u,
            .state = POSTING_COLUMNS_STATE_PLANNED,
        },
        .written = (core_str_t){"Ed\x02\"{\xC3", 6u},
        .text = (core_str_t){"Safe\n\"line\"", 11u},
    };
}

typedef struct posting_columns_text_test_req {
    rows_fill_fn fill;
    const void *subject;
    const rows_table *table;
} posting_columns_text_test_req;

static const json_value_t *posting_columns_text_test_dom(ctest_t *test, const posting_columns_text_test_req *req,
                                                         core_arena_t *arena) {
    rows_reply reply = {.fill_data = req->fill, .subject = req->subject, .table = req->table};
    call_reply fixed = {0};
    rows_data data;
    rows_place place = {0};
    core_buf_t out;
    const json_value_t *root = NULL;
    rows_words words = {
        .place = posting_columns_text_test_work,
        .capacity = sizeof posting_columns_text_test_work,
        .shown = posting_columns_text_test_clean,
        .broken = core_str_from_cstr("?"),
    };
    uint32_t bytes = rows_prepare(&reply, posting_columns_text_test_conn, &fixed);
    CHECK(test, fixed.overflow == 0u && bytes <= sizeof posting_columns_text_test_tail);
    rows_fill_asked(&reply, &fixed, posting_columns_text_test_tail);
    CHECK(test, rows_data_open(&data, posting_columns_text_test_tail, bytes, req->table));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, core_buf_init(&out, posting_columns_text_test_json, sizeof posting_columns_text_test_json));
    CHECK(test, json_w_init(&posting_columns_text_test_writer, &out));
    CHECK(test, rows_data_write(&data, place, &words, &posting_columns_text_test_writer));
    CHECK(test, json_w_done(&posting_columns_text_test_writer));
    (void)core_arena_init(arena, posting_columns_text_test_arena_mem, sizeof posting_columns_text_test_arena_mem);
    CHECK_EQ_U64(test, json_parse(arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}), JSON_OK);
    return root;
}

static void posting_columns_text_test_expect_str(ctest_t *test, const json_value_t *obj,
                                                 const char *key, const char *want) {
    core_str_t got = {NULL, 0};
    CHECK(test, json_get_str(json_obj_get(obj, core_str_from_cstr(key)), &got));
    CHECK(test, core_str_eq(got, core_str_from_cstr(want)));
}

static void posting_columns_text_test_init_masked(void) {
    core_str_t dirty = core_str_from_cstr("A\x01" "B");
    posting_columns_text_test_waiting = (posting_columns_waiting){
        .item = {.title = dirty, .channel = dirty, .leaves_words = dirty, .needs = dirty,
                 .step = dirty, .picture = core_str_from_cstr("pic-01"), .lang = dirty,
                 .has_item_id = 1u, .has_post_id = 1u, .state = POSTING_COLUMNS_STATE_PLANNED},
        .beginning = dirty,
    };
    posting_columns_text_test_full = (posting_columns_text_test_bundle){
        .show = {.item = posting_columns_text_test_waiting.item,
                 .goes_to = dirty, .prices = dirty, .button = dirty, .deed_words = dirty,
                 .written = dirty, .text = core_str_from_cstr("T\x01" "U"),
                 .hash = core_str_from_cstr("abcdef0123456789"), .state_says = dirty,
                 .channel_state = POSTING_COLUMNS_CHANNEL_ON},
        .picture = {.picture = core_str_from_cstr("pic-02"), .name = dirty, .has_item_id = 1u},
        .place = {.channel = dirty, .address = dirty, .has_item_id = 1u,
                  .state = POSTING_COLUMNS_STATE_POSTED},
    };
}

static void posting_columns_text_test_masked_control_bytes(ctest_t *test) {
    static const char *const show_keys[] = {
        "title", "channel", "leaves_words", "needs", "step", "lang",
        "goes_to", "prices", "button", "deed_words", "written", "state_says",
    };
    const posting_columns_text_test_req full_req = {posting_columns_text_test_fill_full,
                                                    &posting_columns_text_test_full,
                                                    &posting_columns_show_table};
    const posting_columns_text_test_req wait_req = {posting_columns_text_test_fill_waiting,
                                                    &posting_columns_text_test_waiting,
                                                    &posting_columns_waiting_table};
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *item = NULL;
    posting_columns_text_test_init_masked();
    root = posting_columns_text_test_dom(test, &full_req, &arena);
    for (uint32_t index = 0; index < sizeof show_keys / sizeof show_keys[0]; index++) {
        posting_columns_text_test_expect_str(test, root, show_keys[index], "A B");
    }
    posting_columns_text_test_expect_str(test, root, "text", "T\x01" "U");
    posting_columns_text_test_expect_str(test, root, "picture", "pic-01");
    item = json_at(json_obj_get(root, core_str_from_cstr("pictures")), 0u);
    posting_columns_text_test_expect_str(test, item, "name", "A B");
    item = json_at(json_obj_get(root, core_str_from_cstr("places")), 0u);
    posting_columns_text_test_expect_str(test, item, "channel", "A B");
    posting_columns_text_test_expect_str(test, item, "address", "A B");
    root = posting_columns_text_test_dom(test, &wait_req, &arena);
    posting_columns_text_test_expect_str(test, root, "beginning", "A B");
}

static void posting_columns_text_test_hostile_json(ctest_t *test) {
    const posting_columns_text_test_req show_req = {posting_columns_text_test_fill_show,
                                                    &posting_columns_text_test_show,
                                                    &posting_columns_show_table};
    core_arena_t arena;
    posting_columns_text_test_init_hostile();
    CHECK(test, posting_columns_text_test_dom(test, &show_req, &arena) != NULL);
}

CTEST_SUITE("posting_columns_text",
            {"channel_basic", posting_columns_text_test_channel_basic},
            {"channel_bounds", posting_columns_text_test_channel_bounds},
            {"beginning_lengths", posting_columns_text_test_beginning_lengths},
            {"beginning_spaces", posting_columns_text_test_beginning_spaces},
            {"beginning_small_room", posting_columns_text_test_beginning_small_room},
            {"beginning_utf8", posting_columns_text_test_beginning_utf8},
            {"masked_control_bytes", posting_columns_text_test_masked_control_bytes},
            {"hostile_json", posting_columns_text_test_hostile_json})
