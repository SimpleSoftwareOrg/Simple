#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

enum {
    POSTING_COLUMNS_TEST_TAIL_ROOM = 65488,
    POSTING_COLUMNS_TEST_JSON_ROOM = 65536,
    POSTING_COLUMNS_TEST_WORK_ROOM = 16384,
    POSTING_COLUMNS_TEST_ARENA_ROOM = 65536
};

static const uint64_t posting_columns_test_conn = 13835058055282163719u;

typedef struct posting_columns_test_full {
    posting_columns_show show;
    posting_columns_picture pictures[4];
    posting_columns_place places[16];
    uint32_t picture_count;
    uint32_t place_count;
} posting_columns_test_full;

static unsigned char posting_columns_test_tail[POSTING_COLUMNS_TEST_TAIL_ROOM];
static char posting_columns_test_digits[ROWS_DIGITS_BYTES];
static char posting_columns_test_work[POSTING_COLUMNS_TEST_WORK_ROOM];
static char posting_columns_test_json[POSTING_COLUMNS_TEST_JSON_ROOM];
static unsigned char posting_columns_test_arena_mem[POSTING_COLUMNS_TEST_ARENA_ROOM];
static char posting_columns_test_cyrillic[POSTING_COLUMNS_TEXT_MAX_BYTES + 4];
static posting_columns_waiting posting_columns_test_waiting;
static posting_columns_show posting_columns_test_show;
static posting_columns_test_full posting_columns_test_bundle;
static json_writer_t posting_columns_test_writer;

static void posting_columns_test_fill_waiting(rows *builder, const void *subject) {
    posting_columns_put_waiting(builder, subject);
}

static void posting_columns_test_fill_show(rows *builder, const void *subject) {
    posting_columns_put_show(builder, subject);
}

static void posting_columns_test_fill_full(rows *builder, const void *subject) {
    const posting_columns_test_full *full = subject;
    posting_columns_put_show(builder, &full->show);
    for (uint32_t index = 0; index < full->picture_count; index++) {
        posting_columns_put_picture(builder, &full->pictures[index]);
    }
    for (uint32_t index = 0; index < full->place_count; index++) {
        posting_columns_put_place(builder, &full->places[index]);
    }
}

static uint32_t posting_columns_test_collect(rows_fill_fn fill, const void *subject,
                                             const rows_table *table, rows_data *data) {
    rows_reply reply = {.fill_data = fill, .subject = subject, .table = table};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, posting_columns_test_conn, &fixed);
    if (fixed.overflow != 0u || fixed.is_error != 0u || bytes > sizeof posting_columns_test_tail) {
        return UINT32_MAX;
    }
    rows_fill_asked(&reply, &fixed, posting_columns_test_tail);
    if (bytes > 0u && !rows_data_open(data, posting_columns_test_tail, bytes, table)) {
        return UINT32_MAX;
    }
    return bytes;
}

static core_str_t posting_columns_test_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), posting_columns_test_digits);
}

static bool posting_columns_test_cell_is(const rows_data *data, rows_place place,
                                         const char *name, const char *want) {
    core_str_t got = posting_columns_test_cell(data, place, name);
    return got.ptr != NULL && core_str_eq(got, core_str_from_cstr(want));
}

static void posting_columns_test_fill_id(uint8_t out[POSTING_COLUMNS_ID_BYTES], uint8_t seed) {
    for (uint8_t index = 0; index < POSTING_COLUMNS_ID_BYTES; index++) {
        out[index] = (uint8_t)(seed + index);
    }
}

static void posting_columns_test_init_item(posting_columns_item *item) {
    *item = (posting_columns_item){
        .title = core_str_from_cstr("Friday Night"),
        .channel = core_str_from_cstr("Telegram weekly"),
        .leaves_words = core_str_from_cstr("tomorrow morning"),
        .needs = core_str_from_cstr("approval"),
        .step = core_str_from_cstr("review"),
        .picture = core_str_from_cstr("pic-01"),
        .lang = core_str_from_cstr("en"),
        .leaves = 1800001000,
        .night = 20800,
        .has_item_id = 1u,
        .has_post_id = 1u,
        .has_pub_id = 1u,
        .has_night = 1u,
        .state = POSTING_COLUMNS_STATE_NEEDS_YES,
        .step_kind = 2u,
        .picture_state = POSTING_COLUMNS_PICTURE_THERE,
        .test = 1u,
        .can_approve = 1u,
    };
    posting_columns_test_fill_id(item->item_id, 0x10u);
    posting_columns_test_fill_id(item->post_id, 0x20u);
    posting_columns_test_fill_id(item->pub_id, 0x30u);
}

static const char posting_columns_test_hash_64[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static void posting_columns_test_init_show(posting_columns_show *show) {
    *show = (posting_columns_show){
        .goes_to = core_str_from_cstr("@example_channel"),
        .prices = core_str_from_cstr("10 EUR"),
        .button = core_str_from_cstr("Tickets"),
        .deed_words = core_str_from_cstr("New post"),
        .written = core_str_from_cstr("Editor One"),
        .text = core_str_from_cstr("Line one\nLine two"),
        .hash = core_str_from_cstr(posting_columns_test_hash_64),
        .state_says = core_str_from_cstr("Waiting for yes"),
        .starts = 1800002000,
        .ends = 1800005600,
        .revision = 4u,
        .day = 20801,
        .unread = 0u,
        .has_event_id = 1u,
        .has_day = 1u,
        .deed = POSTING_COLUMNS_DEED_NEW,
        .channel_state = POSTING_COLUMNS_CHANNEL_ON,
        .can_delete = 1u,
    };
    posting_columns_test_init_item(&show->item);
    posting_columns_test_fill_id(show->event_id, 0x40u);
}

static void posting_columns_test_init_bundle(void) {
    posting_columns_test_init_show(&posting_columns_test_bundle.show);
    posting_columns_test_bundle.picture_count = 4u;
    posting_columns_test_bundle.place_count = 16u;
    for (uint32_t index = 0; index < 4u; index++) {
        posting_columns_test_fill_id(posting_columns_test_bundle.pictures[index].item_id, (uint8_t)(0x60u + index));
        posting_columns_test_bundle.pictures[index].has_item_id = 1u;
        posting_columns_test_bundle.pictures[index].picture = core_str_from_cstr("pic-01");
        posting_columns_test_bundle.pictures[index].name = core_str_from_cstr("Poster");
    }
    for (uint32_t index = 0; index < 16u; index++) {
        posting_columns_test_fill_id(posting_columns_test_bundle.places[index].item_id, (uint8_t)(0x70u + index));
        posting_columns_test_bundle.places[index].has_item_id = 1u;
        posting_columns_test_bundle.places[index].channel = core_str_from_cstr("Telegram");
        posting_columns_test_bundle.places[index].state = POSTING_COLUMNS_STATE_POSTED;
        posting_columns_test_bundle.places[index].since = 1800000000 + (int64_t)index;
        posting_columns_test_bundle.places[index].address = core_str_from_cstr("@example_place");
    }
}

typedef struct posting_columns_test_pair {
    const char *name;
    const char *want;
} posting_columns_test_pair;

static void posting_columns_test_check_pairs(ctest_t *test, const rows_data *data,
                                             const posting_columns_test_pair *pairs, uint32_t count) {
    rows_place place = {0};
    CHECK(test, rows_data_next(data, &place));
    for (uint32_t index = 0; index < count; index++) {
        if (pairs[index].want == NULL) {
            CHECK(test, posting_columns_test_cell(data, place, pairs[index].name).ptr == NULL);
        } else {
            CHECK(test, posting_columns_test_cell_is(data, place, pairs[index].name, pairs[index].want));
        }
    }
}

static void posting_columns_test_full_waiting(ctest_t *test) {
    static const posting_columns_test_pair pairs[] = {
        {"id", "101112131415161718191a1b1c1d1e1f"},
        {"open", "post:202122232425262728292a2b2c2d2e2f"},
        {"post", "202122232425262728292a2b2c2d2e2f"},
        {"pub", "303132333435363738393a3b3c3d3e3f"},
        {"title", "Friday Night"}, {"night", "20800"}, {"channel", "Telegram weekly"},
        {"state", "needs_a_yes"}, {"state_words", "Needs a yes"}, {"leaves", "1800001000"},
        {"leaves_words", "tomorrow morning"}, {"needs", "approval"}, {"step", "review"},
        {"step_kind", "2"}, {"beginning", "First line of post"}, {"picture", "pic-01"},
        {"picture_state", "1"}, {"lang", "en"}, {"test", "1"}, {"can_approve", NULL},
    };
    rows_data data;
    rows_place bad = {0};
    uint32_t bytes = 0;
    posting_columns_test_init_item(&posting_columns_test_waiting.item);
    posting_columns_test_waiting.beginning = core_str_from_cstr("First line of post");
    bytes = posting_columns_test_collect(posting_columns_test_fill_waiting, &posting_columns_test_waiting,
                                         &posting_columns_waiting_table, &data);
    CHECK(test, bytes != UINT32_MAX);
    CHECK(test, !rows_data_unnamed(&data, &bad));
    CHECK(test, !rows_data_idless(&data, &bad));
    posting_columns_test_check_pairs(test, &data, pairs, sizeof pairs / sizeof pairs[0]);
}

static void posting_columns_test_full_show(ctest_t *test) {
    static const posting_columns_test_pair pairs[] = {
        {"id", "101112131415161718191a1b1c1d1e1f"},
        {"state", "needs_a_yes"}, {"state_words", "Needs a yes"},
        {"event", "404142434445464748494a4b4c4d4e4f"},
        {"revision", "4"}, {"goes_to", "@example_channel"}, {"day", "20801"},
        {"starts", "1800002000"}, {"ends", "1800005600"}, {"prices", "10 EUR"},
        {"button", "Tickets"}, {"deed", "1"}, {"deed_words", "New post"},
        {"written", "Editor One"}, {"text", "Line one\nLine two"},
        {"hash", posting_columns_test_hash_64}, {"state_says", "Waiting for yes"},
        {"channel_state", "on"}, {"channel_state_words", "On"},
        {"can_delete", "1"}, {"unread", "0"},
    };
    rows_data data;
    rows_place bad = {0};
    posting_columns_test_init_bundle();
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_full, &posting_columns_test_bundle,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    CHECK(test, !rows_data_unnamed(&data, &bad));
    CHECK(test, !rows_data_idless(&data, &bad));
    posting_columns_test_check_pairs(test, &data, pairs, sizeof pairs / sizeof pairs[0]);
}

static void posting_columns_test_clear_optionals(void) {
    posting_columns_test_init_show(&posting_columns_test_show);
    posting_columns_test_show.item.has_post_id = 0u;
    posting_columns_test_show.item.has_pub_id = 0u;
    posting_columns_test_show.item.has_night = 0u;
    posting_columns_test_show.item.leaves = 0;
    posting_columns_test_show.item.state = 0u;
    posting_columns_test_show.has_event_id = 0u;
    posting_columns_test_show.hash = (core_str_t){NULL, 0};
    posting_columns_test_show.has_day = 0u;
    posting_columns_test_show.starts = -5;
    posting_columns_test_show.ends = 0;
    posting_columns_test_show.deed = 0u;
    posting_columns_test_show.channel_state = 9u;
    posting_columns_test_show.text = (core_str_t){NULL, 0};
}

static void posting_columns_test_optional_omissions(ctest_t *test) {
    static const posting_columns_test_pair missing[] = {
        {"open", NULL}, {"post", NULL}, {"pub", NULL}, {"night", NULL}, {"leaves", NULL},
        {"state", NULL}, {"state_words", NULL}, {"event", NULL}, {"hash", NULL}, {"day", NULL},
        {"starts", NULL}, {"ends", NULL}, {"deed", NULL}, {"channel_state", NULL},
        {"channel_state_words", NULL}, {"text", NULL}, {"unread", "1024"},
    };
    rows_data data;
    posting_columns_test_init_show(&posting_columns_test_show);
    posting_columns_test_show.item.has_item_id = 0u;
    CHECK_EQ_U64(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                                    &posting_columns_show_table, &data), 0u);
    posting_columns_put_show(NULL, &posting_columns_test_show);
    posting_columns_put_waiting(NULL, NULL);
    posting_columns_put_picture(NULL, NULL);
    posting_columns_put_place(NULL, NULL);
    posting_columns_test_clear_optionals();
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    posting_columns_test_check_pairs(test, &data, missing, sizeof missing / sizeof missing[0]);
}

static void posting_columns_test_prepare_marks(void) {
    posting_columns_test_init_show(&posting_columns_test_show);
    posting_columns_test_show.goes_to = core_str_from_cstr("MARK_GOES");
    posting_columns_test_show.item.title = core_str_from_cstr("MARK_TITLE");
    posting_columns_test_show.prices = core_str_from_cstr("MARK_PRICE");
    posting_columns_test_show.button = core_str_from_cstr("MARK_BTN");
    posting_columns_test_show.text = core_str_from_cstr("MARK_TEXT");
    posting_columns_test_show.item.picture = core_str_from_cstr("MARK_PIC");
    posting_columns_test_show.deed_words = core_str_from_cstr("MARK_DEED");
    posting_columns_test_show.hash = core_str_from_cstr(posting_columns_test_hash_64);
}

static void posting_columns_test_check_absent(ctest_t *test, const rows_data *data,
                                              const char *const *names, uint32_t count) {
    rows_place place = {0};
    CHECK(test, rows_data_next(data, &place));
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, names[index] == NULL || posting_columns_test_cell(data, place, names[index]).ptr == NULL);
    }
}

static void posting_columns_test_check_one_bit(ctest_t *test, uint32_t bit,
                                               const char *first_col, const char *second_col) {
    rows_data data;
    rows_place place = {0};
    posting_columns_test_show.unread = bit;
    posting_columns_test_show.item.can_approve = 1u;
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, posting_columns_test_cell_is(&data, place, "can_approve", "0"));
    if (first_col != NULL) {
        CHECK(test, posting_columns_test_cell(&data, place, first_col).ptr == NULL);
    }
    if (second_col != NULL) {
        CHECK(test, posting_columns_test_cell(&data, place, second_col).ptr == NULL);
    }
}

static void posting_columns_test_unread_bits(ctest_t *test) {
    static const uint32_t bits[12] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048};
    static const char *const first[12] = {
        "goes_to", "leaves", "title", "day", "starts", NULL,
        "button", "text", "picture", "deed", "hash", NULL,
    };
    static const char *const second[12] = {
        NULL, "leaves_words", NULL, "night", "ends", NULL, NULL, NULL, "picture_state", "deed_words", NULL, NULL,
    };
    rows_data data;
    rows_place place = {0};
    posting_columns_test_prepare_marks();
    for (uint32_t index = 0u; index < 12u; index++) {
        posting_columns_test_check_one_bit(test, bits[index], first[index], second[index]);
    }
    posting_columns_test_show.unread = 4095u;
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    posting_columns_test_check_absent(test, &data, first, 11u);
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, posting_columns_test_cell_is(&data, place, "prices", "MARK_PRICE"));
}

static void posting_columns_test_fill_cyrillic(void) {
    for (size_t offset = 0; offset < sizeof posting_columns_test_cyrillic; offset += 2u) {
        posting_columns_test_cyrillic[offset] = (char)0xD0;
        posting_columns_test_cyrillic[offset + 1u] = (char)0x94;
    }
}

static void posting_columns_test_check_text_case(ctest_t *test, size_t len, bool kept, const char *unread) {
    rows_data data;
    rows_place place = {0};
    posting_columns_test_show.text = (core_str_t){posting_columns_test_cyrillic, len};
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    CHECK(test, rows_data_next(&data, &place));
    if (kept) {
        CHECK_EQ_U64(test, posting_columns_test_cell(&data, place, "text").len, len);
    } else {
        CHECK(test, posting_columns_test_cell(&data, place, "text").ptr == NULL);
    }
    CHECK(test, posting_columns_test_cell_is(&data, place, "unread", unread));
}

static void posting_columns_test_text_lengths(ctest_t *test) {
    posting_columns_test_init_show(&posting_columns_test_show);
    posting_columns_test_fill_cyrillic();
    posting_columns_test_check_text_case(test, 0u, false, "0");
    posting_columns_test_check_text_case(test, 2u, true, "0");
    posting_columns_test_check_text_case(test, 8192u, true, "0");
    posting_columns_test_check_text_case(test, 8193u, false, "128");
}

static core_str_t posting_columns_test_clean(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void posting_columns_test_check_hash_case(ctest_t *test, core_str_t hash,
                                                 bool kept, const char *unread) {
    rows_data data;
    rows_place place = {0};
    posting_columns_test_show.hash = hash;
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    CHECK(test, rows_data_next(&data, &place));
    if (kept) {
        CHECK(test, core_str_eq(posting_columns_test_cell(&data, place, "hash"), hash));
    } else {
        CHECK(test, posting_columns_test_cell(&data, place, "hash").ptr == NULL);
    }
    CHECK(test, posting_columns_test_cell_is(&data, place, "unread", unread));
}

static void posting_columns_test_hash_validation(ctest_t *test) {
    static const char hash_65[] =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0";
    static const char *const bad_hashes[] = {"", "A", "g", "/", ":", "`", " ", "a\x01"};
    posting_columns_test_init_show(&posting_columns_test_show);
    posting_columns_test_check_hash_case(test, core_str_from_cstr("a"), true, "0");
    posting_columns_test_check_hash_case(test, core_str_from_cstr(posting_columns_test_hash_64), true, "0");
    posting_columns_test_check_hash_case(test, (core_str_t){NULL, 0}, false, "1024");
    posting_columns_test_check_hash_case(test, (core_str_t){hash_65, 65u}, false, "1024");
    for (uint32_t index = 0; index < sizeof bad_hashes / sizeof bad_hashes[0]; index++) {
        posting_columns_test_check_hash_case(test, core_str_from_cstr(bad_hashes[index]), false, "1024");
    }
    posting_columns_test_show.unread = 1024u;
    posting_columns_test_check_hash_case(test, core_str_from_cstr(posting_columns_test_hash_64), false, "1024");
}

static void posting_columns_test_check_channel_words(ctest_t *test) {
    static const char *const keys[5] = {"on", "off", "stopped", "by_hand", "disabled"};
    static const char *const shown[5] = {"On", "Off", "Stopped", "By hand", "Disabled"};
    rows_data data;
    for (uint8_t state = 1u; state <= 5u; state++) {
        rows_place place = {0};
        posting_columns_test_show.channel_state = state;
        CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                                 &posting_columns_show_table, &data) != UINT32_MAX);
        CHECK(test, rows_data_next(&data, &place));
        CHECK(test, posting_columns_test_cell_is(&data, place, "channel_state", keys[state - 1u]));
        CHECK(test, posting_columns_test_cell_is(&data, place, "channel_state_words", shown[state - 1u]));
    }
}

static void posting_columns_test_state_and_channel_pairs(ctest_t *test) {
    rows_data data;
    posting_columns_test_init_show(&posting_columns_test_show);
    for (uint8_t state = 1u; state <= 23u; state++) {
        rows_place place = {0};
        posting_columns_test_show.item.state = state;
        CHECK(test, posting_columns_test_collect(posting_columns_test_fill_show, &posting_columns_test_show,
                                                 &posting_columns_show_table, &data) != UINT32_MAX);
        CHECK(test, rows_data_next(&data, &place));
        CHECK(test, posting_columns_test_cell_is(&data, place, "state", posting_columns_state_word(state)));
        CHECK(test, posting_columns_test_cell_is(&data, place, "state_words", posting_columns_state_short(state)));
    }
    posting_columns_test_check_channel_words(test);
}

static const json_value_t *posting_columns_test_write_dom(ctest_t *test, const rows_data *data,
                                                           core_arena_t *arena) {
    rows_place place = {0};
    core_buf_t out;
    const json_value_t *root = NULL;
    rows_words words = {
        .place = posting_columns_test_work,
        .capacity = sizeof posting_columns_test_work,
        .shown = posting_columns_test_clean,
        .broken = core_str_from_cstr("?"),
    };
    CHECK(test, rows_data_next(data, &place));
    CHECK(test, core_buf_init(&out, posting_columns_test_json, sizeof posting_columns_test_json));
    CHECK(test, json_w_init(&posting_columns_test_writer, &out));
    CHECK(test, rows_data_write(data, place, &words, &posting_columns_test_writer));
    CHECK(test, json_w_done(&posting_columns_test_writer));
    (void)core_arena_init(arena, posting_columns_test_arena_mem, sizeof posting_columns_test_arena_mem);
    CHECK_EQ_U64(test, json_parse(arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}), JSON_OK);
    return root;
}

static void posting_columns_test_place_shape(ctest_t *test) {
    rows_data data;
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *first = NULL;
    core_str_t value = {NULL, 0};
    posting_columns_test_init_bundle();
    posting_columns_test_bundle.picture_count = 0u;
    posting_columns_test_bundle.place_count = 1u;
    CHECK(test, posting_columns_test_collect(posting_columns_test_fill_full, &posting_columns_test_bundle,
                                             &posting_columns_show_table, &data) != UINT32_MAX);
    root = posting_columns_test_write_dom(test, &data, &arena);
    first = json_at(json_obj_get(root, core_str_from_cstr("places")), 0u);
    CHECK(test, json_obj_get(first, core_str_from_cstr("open")) == NULL);
    CHECK(test, json_get_str(json_obj_get(first, core_str_from_cstr("state")), &value));
    CHECK(test, core_str_eq(value, core_str_from_cstr("posted")));
    CHECK(test, json_get_str(json_obj_get(first, core_str_from_cstr("state_words")), &value));
    CHECK(test, core_str_eq(value, core_str_from_cstr("Posted")));
}

static void posting_columns_test_big_reply_budget(ctest_t *test) {
    rows_data data;
    core_arena_t arena;
    uint32_t bytes = 0;
    posting_columns_test_init_bundle();
    posting_columns_test_fill_cyrillic();
    posting_columns_test_bundle.show.text = (core_str_t){posting_columns_test_cyrillic, 8192u};
    bytes = posting_columns_test_collect(posting_columns_test_fill_full, &posting_columns_test_bundle,
                                         &posting_columns_show_table, &data);
    CHECK(test, bytes > 8192u && bytes < 65488u);
    CHECK(test, posting_columns_test_write_dom(test, &data, &arena) != NULL);
}

CTEST_SUITE("posting_columns",
            {"full_waiting", posting_columns_test_full_waiting},
            {"full_show", posting_columns_test_full_show},
            {"optional_omissions", posting_columns_test_optional_omissions},
            {"unread_bits", posting_columns_test_unread_bits},
            {"text_lengths", posting_columns_test_text_lengths},
            {"hash_validation", posting_columns_test_hash_validation},
            {"state_and_channel_pairs", posting_columns_test_state_and_channel_pairs},
            {"place_shape", posting_columns_test_place_shape},
            {"big_reply_budget", posting_columns_test_big_reply_budget})
