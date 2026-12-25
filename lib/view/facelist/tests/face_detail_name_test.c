#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/facelist/face_detail.h"

enum {
    NAME_SHAPE = 1,
    NAME_TAIL_CAP = 65488,
    NAME_OUT_CAP = 256,
    NAME_HUGE_LEN = 60000
};

static const rows_field name_fields[] = {
    {.name = "id", .shape = NAME_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "title", .shape = NAME_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_STAFF, .label = "Title"},
};
static const rows_table name_table = {.columns = name_fields, .shape = NAME_SHAPE, .column_count = 2};

static unsigned char name_tail[NAME_TAIL_CAP];
static char name_huge[NAME_HUGE_LEN + 1];
static char name_out_room[NAME_OUT_CAP];
static char name_want[NAME_OUT_CAP];

typedef struct name_subject {
    core_str_t title;
    bool has_row;
    bool has_cell;
} name_subject;

static void name_fill(rows *builder, const void *subject_ptr) {
    const name_subject *subject = subject_ptr;
    if (!subject->has_row) return;
    rows_begin(builder, NAME_SHAPE);
    rows_text_data(builder, 1, core_str_from_cstr("row1"));
    if (subject->has_cell) rows_text_data(builder, 2, subject->title);
}

static bool name_open_data(rows_data *data, const name_subject *subject, uint32_t *bytes_out) {
    rows_reply reply = {.fill = name_fill, .fill_data = name_fill, .subject = subject, .table = &name_table};
    if (!rows_collect(&reply, name_tail, sizeof name_tail, bytes_out)) return false;
    return rows_data_open(data, name_tail, *bytes_out, &name_table);
}

static face_detail_ask name_make_ask(void) {
    return (face_detail_ask){
        .table = &name_table,
        .name = core_str_from_cstr("item"),
        .read = core_str_from_cstr("desk.item"),
        .title = core_str_from_cstr("Item"),
        .icon = core_str_from_cstr("info"),
        .headline = "title",
    };
}

static void name_fill_cyrillic(char *target, size_t pairs, bool extra_ascii) {
    size_t place = 0;
    for (size_t index = 0; index < pairs; index++) {
        target[place] = (char)0xD0;
        target[place + 1] = (char)0xB0;
        place += 2;
    }
    if (extra_ascii) {
        target[place] = 'x';
        place++;
    }
    target[place] = '\0';
}

static void name_check_text(ctest_t *test, core_str_t input, const char *expected) {
    name_subject subject = {.title = input, .has_row = true, .has_cell = true};
    rows_data data;
    uint32_t bytes = 0;
    core_buf_t out;
    face_detail_ask ask = name_make_ask();
    CHECK(test, name_open_data(&data, &subject, &bytes));
    CHECK(test, core_buf_init(&out, name_out_room, sizeof name_out_room));
    CHECK(test, face_detail_name(&ask, &data, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), expected);
    CHECK(test, core_buf_len(&out) <= 159);
}

static void name_check_false(ctest_t *test, core_str_t input) {
    name_subject subject = {.title = input, .has_row = true, .has_cell = true};
    rows_data data;
    uint32_t bytes = 0;
    core_buf_t out;
    face_detail_ask ask = name_make_ask();
    CHECK(test, name_open_data(&data, &subject, &bytes));
    CHECK(test, core_buf_init(&out, name_out_room, sizeof name_out_room));
    core_buf_put_str(&out, core_str_from_cstr("keep"));
    CHECK(test, !face_detail_name(&ask, &data, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "keep");
}

static void t_face_detail_name_latin_edges(ctest_t *test) {
    char source[164];
    memset(source, 'a', 158);
    source[158] = '\0';
    name_check_text(test, core_str_from_cstr(source), source);
    source[158] = 'a';
    source[159] = '\0';
    name_check_text(test, core_str_from_cstr(source), source);
    memset(name_want, 'a', 156);
    memcpy(name_want + 156, "\xE2\x80\xA6", 4);
    source[159] = 'a';
    source[160] = '\0';
    name_check_text(test, core_str_from_cstr(source), name_want);
    source[160] = 'a';
    source[161] = '\0';
    name_check_text(test, core_str_from_cstr(source), name_want);
}

static void t_face_detail_name_cyrillic_edges(ctest_t *test) {
    char source[168];
    name_fill_cyrillic(source, 79, false);
    name_check_text(test, core_str_from_cstr(source), source);
    name_fill_cyrillic(source, 79, true);
    name_check_text(test, core_str_from_cstr(source), source);
    name_fill_cyrillic(name_want, 78, false);
    memcpy(name_want + 156, "\xE2\x80\xA6", 4);
    name_fill_cyrillic(source, 80, false);
    name_check_text(test, core_str_from_cstr(source), name_want);
    name_fill_cyrillic(source, 80, true);
    name_check_text(test, core_str_from_cstr(source), name_want);
}

static void t_face_detail_name_emoji_over_border(ctest_t *test) {
    char source[180];
    memset(source, 'a', 150);
    memcpy(source + 150, "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80", 12);
    memset(name_want, 'a', 150);
    memcpy(name_want + 150, "\xE2\x80\xA6", 4);
    name_check_text(test, core_str_from_cstr(source), name_want);
    memset(source, 'a', 148);
    memcpy(source + 148, "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80", 12);
    name_check_text(test, core_str_from_cstr(source), source);
    memset(source, 'a', 152);
    memcpy(source + 152, "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8", 9);
    memset(name_want, 'a', 152);
    memcpy(name_want + 152, "\xE2\x80\xA6", 4);
    name_check_text(test, core_str_from_cstr(source), name_want);
}

static void t_face_detail_name_blanks_hidden_broken_breaks(ctest_t *test) {
    name_check_false(test, core_str_from_cstr("   \t\r\n  "));
    for (uint32_t place = 0; place < 200; place += 4) memcpy(name_huge + place, place == 0 ? "\xF0\x9F\x91\x8D" : "\xF0\x9F\x8F\xBB", 4);
    name_check_false(test, (core_str_t){.ptr = name_huge, .len = 200});
    name_check_false(test, core_str_from_cstr("\xE2\x80\x8B\xE2\x80\x8F\xE2\x80\xAE"));
    name_check_text(test, core_str_from_cstr("  one\r\ntwo\t\x01three  "), "one two three");
    name_check_text(test, core_str_from_cstr("a\xFF\xFE" "b\xC2"), "a??b?");
    name_check_text(test, core_str_from_cstr("say \"hi\" {now}"), "say \"hi\" {now}");
    name_check_text(test, core_str_from_cstr("\xE2\x9D\xA4\xEF\xB8\x8F north\xE2\x80\x8Fhall"), "\xE2\x9D\xA4\xEF\xB8\x8F northhall");
}

static void t_face_detail_name_sixty_thousand_bytes(ctest_t *test) {
    memset(name_huge, 'z', NAME_HUGE_LEN);
    name_huge[NAME_HUGE_LEN] = '\0';
    memset(name_want, 'z', 156);
    memcpy(name_want + 156, "\xE2\x80\xA6", 4);
    name_check_text(test, (core_str_t){name_huge, NAME_HUGE_LEN}, name_want);
    memset(name_huge, ' ', NAME_HUGE_LEN);
    memcpy(name_huge + 10, "Hall", 4);
    name_check_text(test, (core_str_t){name_huge, NAME_HUGE_LEN}, "Hall");
    for (size_t place = 0; place + 3 <= NAME_HUGE_LEN; place += 3) {
        memcpy(name_huge + place, "\xE2\x80\x8D", 3);
    }
    name_check_false(test, (core_str_t){name_huge, NAME_HUGE_LEN});
}

static void t_face_detail_name_missing_and_closed(ctest_t *test) {
    name_subject gone = {.has_row = false};
    name_subject no_cell = {.has_row = true, .has_cell = false};
    name_subject present = {.title = core_str_from_cstr("Main Hall"), .has_row = true, .has_cell = true};
    rows_data data;
    uint32_t bytes = 0;
    core_buf_t out;
    face_detail_ask ask = name_make_ask();
    CHECK(test, core_buf_init(&out, name_out_room, sizeof name_out_room));
    core_buf_put_str(&out, core_str_from_cstr("keep"));
    CHECK(test, name_open_data(&data, &gone, &bytes));
    CHECK(test, !face_detail_name(&ask, &data, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "keep");
    CHECK(test, name_open_data(&data, &no_cell, &bytes));
    CHECK(test, !face_detail_name(&ask, &data, &out));
    CHECK(test, name_open_data(&data, &present, &bytes));
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_STAFF;
    CHECK(test, !face_detail_name(&ask, &data, &out));
    ask.classes_left_out = 0;
    ask.headline = NULL;
    CHECK(test, !face_detail_name(&ask, &data, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "keep");
}

static void t_face_detail_name_out_too_small_and_null(ctest_t *test) {
    name_subject subject = {.title = core_str_from_cstr("Main Hall"), .has_row = true, .has_cell = true};
    rows_data data;
    uint32_t bytes = 0;
    core_buf_t out;
    face_detail_ask ask = name_make_ask();
    CHECK(test, name_open_data(&data, &subject, &bytes));
    CHECK(test, core_buf_init(&out, name_out_room, 12));
    core_buf_put_str(&out, core_str_from_cstr("pre"));
    CHECK(test, !face_detail_name(&ask, &data, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "pre");
    CHECK(test, core_buf_init(&out, name_out_room, 13));
    core_buf_put_str(&out, core_str_from_cstr("pre"));
    CHECK(test, face_detail_name(&ask, &data, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "preMain Hall");
    CHECK(test, !face_detail_name(NULL, &data, &out));
    CHECK(test, !face_detail_name(&ask, NULL, &out));
    CHECK(test, !face_detail_name(&ask, &data, NULL));
}

CTEST_SUITE("face_detail_name",
            {"latin_edges", t_face_detail_name_latin_edges},
            {"cyrillic_edges", t_face_detail_name_cyrillic_edges},
            {"emoji_over_border", t_face_detail_name_emoji_over_border},
            {"blanks_hidden_broken_breaks", t_face_detail_name_blanks_hidden_broken_breaks},
            {"sixty_thousand_bytes", t_face_detail_name_sixty_thousand_bytes},
            {"missing_and_closed", t_face_detail_name_missing_and_closed},
            {"out_too_small_and_null", t_face_detail_name_out_too_small_and_null})
