#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { LOOK_NIGHT = 1, LOOK_TILL = 2, LOOK_COUNT = 3, LOOK_GUEST = 4, LOOK_TAIL_BYTES = 65488, LOOK_TEXT_BYTES = 40000 };
enum { LOOK_LISTS = 65 };

static const uint64_t look_conn = 13835058055282163719u;
static const uint64_t look_text_conn = 9223372036854775815u;

static const rows_field look_columns[] = {
    {.name = "id", .shape = LOOK_NIGHT, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = 1, .label = "Night"},
    {.name = "sum", .shape = LOOK_NIGHT, .key = 2, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 4, .label = "Sum"},
    {.name = "name", .shape = LOOK_TILL, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Till"},
    {.name = "sum", .shape = LOOK_COUNT, .key = 1, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 4, .label = "Counted"},
    {.name = "name", .shape = LOOK_GUEST, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 5, .label = "Guest"},
};
static const rows_list look_lists[] = {{.name = "tills", .shape = LOOK_TILL, .parent = LOOK_NIGHT},
                                       {.name = "counts", .shape = LOOK_COUNT, .parent = LOOK_TILL},
                                       {.name = "guests", .shape = LOOK_GUEST, .parent = LOOK_NIGHT}};
static const rows_table look_table = {.columns = look_columns, .lists = look_lists, .shape = LOOK_NIGHT, .column_count = 5, .list_count = 3};

typedef struct look_subject {
    uint32_t nights;
    uint32_t tills;
    uint32_t counts;
    uint32_t guests;
} look_subject;

static unsigned char look_tail[LOOK_TAIL_BYTES];
static char look_text[LOOK_TEXT_BYTES];
static core_buf_t look_buffer;

static void look_fill_text(rows *builder, const void *asked) {
    const look_subject *subject = asked;
    for (uint32_t night = 0; night < subject->nights; night++) {
        rows_begin(builder, LOOK_NIGHT);
        rows_literal(builder, "Night ");
        rows_unsigned(builder, 1, night);
        rows_literal(builder, ": ");
        rows_cents(builder, 1, -5);
        rows_literal(builder, " EUR ZQ-HIDDEN-MARK\n");
    }
}

static void look_till(rows *builder, const look_subject *subject) {
    rows_begin(builder, LOOK_TILL);
    rows_text_data(builder, 1, core_str_from_cstr("Bar"));
    for (uint32_t count = 0; count < subject->counts; count++) {
        rows_begin(builder, LOOK_COUNT);
        rows_cents_data(builder, 1, count);
    }
}

static void look_fill_data(rows *builder, const void *asked) {
    const look_subject *subject = asked;
    for (uint32_t night = 0; night < subject->nights; night++) {
        rows_begin(builder, LOOK_NIGHT);
        rows_unsigned_data(builder, 1, night);
        rows_cents_data(builder, 2, -5);
        for (uint32_t till = 0; till < subject->tills; till++) look_till(builder, subject);
        for (uint32_t guest = 0; guest < subject->guests; guest++) {
            rows_begin(builder, LOOK_GUEST);
            rows_text_data(builder, 1, core_str_from_cstr("Guest"));
        }
    }
}

static rows_reply look_reply(const look_subject *subject) {
    return (rows_reply){.fill = look_fill_text, .subject = subject, .fill_data = look_fill_data, .table = &look_table};
}

static bool look_open(const rows_reply *reply, rows_data *data, call_reply *fixed) {
    uint32_t bytes = rows_prepare(reply, look_conn, fixed);
    rows_place found = {0};
    if (fixed->overflow != 0 || fixed->is_error != 0 || bytes > LOOK_TAIL_BYTES) return false;
    rows_fill_asked(reply, fixed, look_tail);
    return rows_data_open(data, look_tail, bytes, &look_table) && !rows_data_unnamed(data, &found);
}

static uint32_t look_rows(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) count++;
    return count;
}

static const char *look_words(uint32_t bytes) {
    if (!core_buf_init(&look_buffer, look_text, sizeof look_text)) return "no place";
    return rows_render(look_tail, bytes, &look_buffer) == ROWS_RENDERED ? core_buf_cstr(&look_buffer) : "not rendered";
}

static void t_one_read_answers_in_both_modes(ctest_t *test) {
    look_subject subject = {.nights = 2, .tills = 1, .counts = 1, .guests = 1};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    rows_data data;
    char digits[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    int64_t cents = 0;
    uint32_t bytes = rows_prepare(&reply, look_text_conn, &fixed);
    rows_fill_asked(&reply, &fixed, look_tail);
    CHECK_EQ_STR(test, look_words(bytes), "Night 0: -0.05 EUR ZQ-HIDDEN-MARK\nNight 1: -0.05 EUR ZQ-HIDDEN-MARK\n");
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK(test, fixed.conn == look_conn);
    CHECK_EQ_U64(test, fixed.rows, 8);
    CHECK_EQ_U64(test, look_rows(&data), 2);
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("sum"), digits), core_str_from_cstr("-0.05")));
    CHECK(test, rows_data_number(&data, place, core_str_from_cstr("sum"), &cents) && cents == -5);
    CHECK_EQ_STR(test, look_words(fixed.bytes), "not rendered");
}

static bool look_marked(uint32_t bytes) {
    static const char mark[] = "ZQ-HIDDEN-MARK";
    for (uint32_t place = 0; place + sizeof mark - 1 <= bytes; place++) {
        if (memcmp(look_tail + place, mark, sizeof mark - 1) == 0) return true;
    }
    return false;
}

static void t_what_only_the_text_says_is_nowhere_in_the_data(ctest_t *test) {
    look_subject subject = {.nights = 3, .tills = 1};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    rows_data data;
    uint32_t bytes = rows_prepare(&reply, look_text_conn, &fixed);
    rows_fill_asked(&reply, &fixed, look_tail);
    CHECK(test, look_marked(bytes));
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK(test, !look_marked(fixed.bytes));
}

static void t_only_bits_63_and_62_together_ask_for_data(ctest_t *test) {
    CHECK(test, rows_looked(13835058055282163712u));
    CHECK(test, rows_looked(UINT64_MAX));
    CHECK(test, !rows_looked(13835058055282163711u));
    CHECK(test, !rows_looked(9223372036854775808u));
    CHECK(test, !rows_looked(9223372036854775807u));
    CHECK(test, !rows_looked(4611686018427387904u));
    CHECK(test, !rows_looked(0));
}

static void t_a_read_without_data_is_not_on_a_page_yet(ctest_t *test) {
    look_subject subject = {.nights = 1};
    rows_reply reply = {.fill = look_fill_text, .subject = &subject};
    call_reply fixed = {0};
    memset(look_tail, 'x', 4);
    CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 1);
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_U64(test, fixed.overflow, 0);
    CHECK_EQ_STR(test, rows_look_why(&fixed), "not on a page yet");
    rows_fill(&reply, look_tail, fixed.bytes);
    CHECK(test, look_tail[0] == 0 && look_tail[1] == 'x');
    look_tail[0] = 'x';
    rows_fill_asked(&reply, &fixed, look_tail);
    CHECK(test, look_tail[0] == 0 && look_tail[1] == 'x');
}

static void t_the_reason_is_told_for_a_look_only(ctest_t *test) {
    call_reply fixed = {.conn = look_conn, .is_error = 1, .bytes = 1};
    CHECK(test, rows_look_why(&fixed) != NULL);
    fixed.bytes = 0;
    CHECK(test, rows_look_why(&fixed) == NULL);
    fixed = (call_reply){.conn = look_conn, .bytes = 1};
    CHECK(test, rows_look_why(&fixed) == NULL);
    fixed = (call_reply){.conn = 7, .is_error = 1, .bytes = 1};
    CHECK(test, rows_look_why(&fixed) == NULL);
    CHECK(test, rows_look_why(NULL) == NULL);
}

static void t_a_refusal_gives_no_word_of_itself_to_a_page(ctest_t *test) {
    look_subject subject = {.nights = 1};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    reply.is_error = 1;
    CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 0);
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_U64(test, fixed.overflow, 0);
    CHECK(test, rows_look_why(&fixed) == NULL);
}

static void t_forty_rows_are_whole_and_of_41_one_more_is_told(ctest_t *test) {
    look_subject subject = {.nights = 40};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, look_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, LOOK_NIGHT), 0);
    subject.nights = 41;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, look_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, LOOK_NIGHT), 1);
}

static void t_a_list_inside_a_row_stops_at_forty_too(ctest_t *test) {
    look_subject subject = {.nights = 2, .tills = 42, .counts = 41, .guests = 43};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    rows_place place = {0};
    rows_data data;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, look_rows(&data), 2);
    while (rows_data_next(&data, &place)) {
        CHECK_EQ_U64(test, rows_data_rest(&data, place, LOOK_TILL), 2);
        CHECK_EQ_U64(test, rows_data_rest(&data, place, LOOK_COUNT), 40);
        CHECK_EQ_U64(test, rows_data_rest(&data, place, LOOK_GUEST), 3);
    }
}

static void t_what_lies_in_a_row_left_out_is_left_out_with_it(ctest_t *test) {
    look_subject subject = {.nights = 41, .tills = 1, .counts = 1, .guests = 1};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, fixed.rows, 40 * 4 + 1);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, LOOK_TILL), 0);
}

static void look_fill_rest(rows *builder, const void *asked) {
    const uint64_t *left = asked;
    rows_begin(builder, LOOK_NIGHT);
    rows_begin(builder, LOOK_TILL);
    rows_rest(builder, LOOK_TILL, *left);
    rows_rest(builder, LOOK_TILL, 2);
}

static void t_a_view_may_count_what_it_never_wrote(ctest_t *test) {
    uint64_t left = 5;
    rows_reply reply = {.fill_data = look_fill_rest, .subject = &left, .table = &look_table};
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, LOOK_TILL), 7);
    left = UINT64_MAX;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, LOOK_TILL), UINT32_MAX);
}

static void look_fill_literal(rows *builder, const void *asked) {
    (void)asked;
    rows_begin(builder, LOOK_NIGHT);
    rows_literal(builder, " CANCELLED");
}

static void look_fill_pad(rows *builder, const void *asked) {
    (void)asked;
    rows_begin(builder, LOOK_NIGHT);
    rows_cents_right(builder, 2, 5, 20);
}

static void look_fill_strange(rows *builder, const void *asked) {
    (void)asked;
    rows_begin(builder, 9);
}

static void look_fill_strange_rest(rows *builder, const void *asked) {
    (void)asked;
    rows_rest(builder, 9, 1);
}

static void look_fill_no_row(rows *builder, const void *asked) {
    (void)asked;
    rows_cents_data(builder, 2, 5);
}

static void look_fill_restore(rows *builder, const void *asked) {
    rows mark = *builder;
    (void)asked;
    rows_begin(builder, LOOK_NIGHT);
    rows_restore(builder, &mark);
}

static void t_a_data_fill_that_would_lose_something_is_refused(ctest_t *test) {
    static const rows_fill_fn fills[] = {look_fill_literal, look_fill_pad,          look_fill_strange,
                                         look_fill_strange_rest, look_fill_no_row, look_fill_restore};
    for (size_t index = 0; index < sizeof fills / sizeof fills[0]; index++) {
        rows_reply reply = {.fill_data = fills[index], .table = &look_table};
        call_reply fixed = {0};
        CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 0);
        CHECK_EQ_U64(test, fixed.overflow, 1);
    }
}

static void t_the_filling_function_of_before_refuses_a_reply_with_data(ctest_t *test) {
    look_subject subject = {.nights = 1};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, look_text_conn, &fixed);
    memset(look_tail, 'x', bytes);
    rows_fill(&reply, look_tail, bytes);
    CHECK_EQ_STR(test, look_words(bytes), "not rendered");
}

static void t_a_table_that_is_missing_or_has_65_lists_is_refused(ctest_t *test) {
    static rows_list lists[LOOK_LISTS];
    static char names[LOOK_LISTS][4];
    rows_table table = {.columns = look_columns, .lists = lists, .shape = LOOK_NIGHT, .column_count = 2, .list_count = 64};
    look_subject subject = {.nights = 1};
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    for (uint32_t index = 0; index < LOOK_LISTS; index++) {
        names[index][0] = 'l';
        names[index][1] = (char)('0' + index / 10u);
        names[index][2] = (char)('0' + index % 10u);
        lists[index] = (rows_list){.name = names[index], .shape = (uint16_t)(index + 2u), .parent = LOOK_NIGHT};
    }
    reply.table = &table;
    CHECK(test, rows_prepare(&reply, look_conn, &fixed) > 0);
    table.list_count = 65;
    CHECK(test, rows_table_sound(&table));
    CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 0);
    CHECK_EQ_U64(test, fixed.overflow, 1);
    reply.table = NULL;
    CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 0);
    CHECK_EQ_U64(test, fixed.overflow, 1);
}

static void look_fill_long(rows *builder, const void *asked) {
    static const char many[LOOK_TAIL_BYTES] = {0};
    const uint32_t *length = asked;
    rows_begin(builder, LOOK_NIGHT);
    rows_text_data(builder, 1, (core_str_t){many, *length});
}

static void t_data_has_65488_bytes_and_never_becomes_text(ctest_t *test) {
    uint32_t length = LOOK_TAIL_BYTES - 7;
    rows_reply reply = {.fill_data = look_fill_long, .subject = &length, .table = &look_table};
    call_reply fixed = {0};
    CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 65488);
    length++;
    CHECK_EQ_U64(test, rows_prepare(&reply, look_conn, &fixed), 0);
    CHECK_EQ_U64(test, fixed.overflow, 1);
}

static void look_from(ctest_t *test, const look_subject *subject, rows_start *start, uint32_t rows) {
    rows_reply reply = look_reply(subject);
    call_reply fixed = {0};
    rows_data data = {0};
    reply.start = start;
    CHECK(test, look_open(&reply, &data, &fixed));
    CHECK_EQ_U64(test, look_rows(&data), rows);
}

static void t_a_look_goes_on_behind_a_row(ctest_t *test) {
    look_subject subject = {.nights = 100, .tills = 2, .counts = 1, .guests = 1};
    rows_start start = {.after = core_str_from_cstr("39")};
    rows_place place = {0};
    rows_data data;
    char digits[ROWS_DIGITS_BYTES];
    look_from(test, &subject, &start, 40);
    CHECK(test, start.found);
    CHECK_EQ_U64(test, start.before, 40);
    rows_reply reply = look_reply(&subject);
    call_reply fixed = {0};
    reply.start = &start;
    CHECK(test, look_open(&reply, &data, &fixed) && rows_data_next(&data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("id"), digits), core_str_from_cstr("40")));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, LOOK_NIGHT), 20);
    start.after = core_str_from_cstr("99");
    look_from(test, &subject, &start, 0);
    CHECK(test, start.found);
    CHECK_EQ_U64(test, start.before, 100);
}

static void t_a_look_behind_a_row_that_is_gone_says_so(ctest_t *test) {
    look_subject subject = {.nights = 5, .tills = 1, .counts = 1, .guests = 1};
    rows_start start = {.after = core_str_from_cstr("Bar"), .found = true};
    look_from(test, &subject, &start, 0);
    CHECK(test, !start.found);
    start = (rows_start){.before = 7, .found = true};
    look_from(test, &subject, &start, 5);
    CHECK_EQ_U64(test, start.before, 7);
}

CTEST_SUITE("rows_look", {"one_read_answers_in_both_modes", t_one_read_answers_in_both_modes},
            {"what_only_the_text_says_is_nowhere_in_the_data", t_what_only_the_text_says_is_nowhere_in_the_data},
            {"only_bits_63_and_62_together_ask_for_data", t_only_bits_63_and_62_together_ask_for_data},
            {"a_read_without_data_is_not_on_a_page_yet", t_a_read_without_data_is_not_on_a_page_yet},
            {"the_reason_is_told_for_a_look_only", t_the_reason_is_told_for_a_look_only},
            {"a_refusal_gives_no_word_of_itself_to_a_page", t_a_refusal_gives_no_word_of_itself_to_a_page},
            {"forty_rows_are_whole_and_of_41_one_more_is_told", t_forty_rows_are_whole_and_of_41_one_more_is_told},
            {"a_list_inside_a_row_stops_at_forty_too", t_a_list_inside_a_row_stops_at_forty_too},
            {"what_lies_in_a_row_left_out_is_left_out_with_it", t_what_lies_in_a_row_left_out_is_left_out_with_it},
            {"a_view_may_count_what_it_never_wrote", t_a_view_may_count_what_it_never_wrote},
            {"a_data_fill_that_would_lose_something_is_refused", t_a_data_fill_that_would_lose_something_is_refused},
            {"the_filling_function_of_before_refuses_a_reply_with_data", t_the_filling_function_of_before_refuses_a_reply_with_data},
            {"a_table_that_is_missing_or_has_65_lists_is_refused", t_a_table_that_is_missing_or_has_65_lists_is_refused},
            {"data_has_65488_bytes_and_never_becomes_text", t_data_has_65488_bytes_and_never_becomes_text},
            {"a_look_goes_on_behind_a_row", t_a_look_goes_on_behind_a_row},
            {"a_look_behind_a_row_that_is_gone_says_so", t_a_look_behind_a_row_that_is_gone_says_so})
