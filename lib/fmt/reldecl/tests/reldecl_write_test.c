#include "ctest/ctest.h"
#include "lib/fmt/reldecl/tests/reldecl_kit.h"

#define NUMBER_MOST "9223372036854775807"
#define FEE "change fee.charged fee "

enum { LONG_ROW_BYTES = 378, LONG_ROWS = 21, LAST_PLACE = 16 };

static reldecl decl;
static reldecl_refusal why;
static reldecl_kit_text given;
static reldecl_kit_text written;

static void comes_back(ctest_t *test, const char *text, uint32_t rows) {
    CHECK(test, reldecl_read(core_str_from_cstr(text), &decl, &why) && decl.count == rows);
    for (uint32_t round = 0; round < 2; round++) {
        reldecl_kit_text *into = round == 0 ? &given : &written;
        reldecl_kit_start(into);
        CHECK(test, reldecl_write(&decl, &into->buf));
        CHECK_EQ_STR(test, core_buf_cstr(&into->buf), text);
        CHECK(test, reldecl_read(core_buf_str(&into->buf), &decl, &why) && decl.count == rows);
    }
}

static void t_every_row_of_the_example_comes_back_with_the_same_bytes(ctest_t *test) {
    comes_back(test, RELDECL_EXAMPLE, 8);
    comes_back(test, RELDECL_FULL, 9);
    CHECK(test, sizeof RELDECL_EXAMPLE == 248 && sizeof RELDECL_FULL == 285);
}

static void becomes(ctest_t *test, const char *row, const char *wanted) {
    CHECK(test, reldecl_read(reldecl_kit_rows(&given, row), &decl, &why));
    reldecl_kit_start(&written);
    CHECK(test, reldecl_write(&decl, &written.buf));
    (void)reldecl_kit_rows(&given, wanted);
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), core_buf_cstr(&given.buf));
}

static void t_numbers_come_back_in_their_usual_form(ctest_t *test) {
    becomes(test, FEE "from +0.40% to +1.00% of price", FEE "from +0.40% to +1% of price");
    becomes(test, FEE "from -0.05% to +12.30% of price", FEE "from -0.05% to +12.30% of price");
    becomes(test, FEE "from -0 to +0", FEE "from +0 to +0");
    becomes(test, FEE "where country=-0 from +1 to +2", FEE "where country=0 from +1 to +2");
    becomes(test, FEE "where country=-3 from -" NUMBER_MOST " to +2", FEE "where country=-3 from -" NUMBER_MOST " to +2");
    becomes(test, "figure a count worse down alarm 7", "figure a count worse down alarm 7");
    becomes(test, "figure a ms worse up alarm 500\nfigure b share worse up alarm 0.05%",
            "figure a ms worse up alarm 500\nfigure b share worse up alarm 0.05%");
}

static void put_long_rows(uint32_t count) {
    reldecl_kit_start(&given);
    reldecl_kit_put(&given, "reldecl 1\n");
    for (uint32_t row = 0; row < count; row++) {
        reldecl_kit_put(&given, "change ");
        reldecl_kit_repeat(&given, 'k', RELDECL_NAME_BYTES);
        reldecl_kit_put(&given, " ");
        reldecl_kit_repeat(&given, 'f', RELDECL_NAME_BYTES);
        for (uint32_t place = 0; place < RELDECL_WHERES; place++) {
            reldecl_kit_put(&given, " where ");
            reldecl_kit_repeat(&given, 'w', RELDECL_NAME_BYTES);
            reldecl_kit_put(&given, "=-" NUMBER_MOST);
        }
        reldecl_kit_put(&given, " from -" NUMBER_MOST " to -" NUMBER_MOST "\n");
    }
}

static core_str_t full_text(uint32_t place_bytes) {
    put_long_rows(LONG_ROWS);
    reldecl_kit_put(&given, "person no ");
    reldecl_kit_repeat(&given, 'a', RELDECL_REASON_BYTES);
    reldecl_kit_put(&given, "\nsays ");
    reldecl_kit_repeat(&given, 'a', RELDECL_SAYS_BYTES);
    reldecl_kit_put(&given, "\nplace ");
    reldecl_kit_repeat(&given, 'a', place_bytes);
    reldecl_kit_put(&given, "\nend\n");
    return core_buf_str(&given.buf);
}

static void t_eight_kilobytes_and_not_one_more(ctest_t *test) {
    core_str_t text = full_text(LAST_PLACE);
    CHECK_EQ_U64(test, text.len, RELDECL_BYTES);
    CHECK(test, reldecl_read(text, &decl, &why));
    reldecl_kit_start(&written);
    CHECK(test, reldecl_write(&decl, &written.buf));
    CHECK(test, core_str_eq(core_buf_str(&written.buf), text));
    CHECK(test, !reldecl_read(full_text(LAST_PLACE + 1), &decl, &why));
    CHECK(test, reldecl_kit_is(&why, RELDECL_BAD_SIZE, 0, "") && decl.count == 0);
}

static reldecl_row *fresh(ctest_t *test, uint32_t place) {
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_FULL), &decl, &why));
    return &decl.rows[place];
}

static void writes_nothing(ctest_t *test) {
    reldecl_kit_start(&written);
    reldecl_kit_put(&written, "before");
    CHECK(test, !reldecl_write(&decl, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "before");
    CHECK(test, !core_buf_overflow(&written.buf));
}

static void t_a_row_filled_by_hand_is_read_back_before_it_counts(ctest_t *test) {
    fresh(test, 2)->name = core_str_from_cstr("a\nnew b");
    writes_nothing(test);
    fresh(test, 0)->low = 56;
    writes_nothing(test);
    fresh(test, 0)->low = INT64_MIN;
    writes_nothing(test);
    fresh(test, 4)->times = RELDECL_TIMES_MOST + 1;
    writes_nothing(test);
    fresh(test, 5)->text = core_str_from_cstr("a ");
    writes_nothing(test);
    fresh(test, 7)->text = (core_str_t){NULL, 3};
    writes_nothing(test);
    fresh(test, 8)->alarm = -1;
    writes_nothing(test);
}

static void t_a_name_with_a_space_is_not_written(ctest_t *test) {
    fresh(test, 0)->field = core_str_from_cstr("a where b=1");
    writes_nothing(test);
    fresh(test, 0)->wheres[0].field = core_str_from_cstr("a=1 where b");
    writes_nothing(test);
    fresh(test, 0)->share_of = (core_str_t){0};
    writes_nothing(test);
    fresh(test, 0)->share_of = (core_str_t){NULL, 3};
    writes_nothing(test);
    fresh(test, 8)->name = core_str_from_cstr("a b");
    writes_nothing(test);
}

static void t_a_value_outside_its_table_is_not_written(ctest_t *test) {
    fresh(test, 0)->where_count = RELDECL_WHERES + 1;
    writes_nothing(test);
    fresh(test, 0)->range = RELDECL_RANGE_NONE;
    writes_nothing(test);
    fresh(test, 8)->unit = RELDECL_UNITS;
    writes_nothing(test);
    fresh(test, 8)->worse = RELDECL_WORSE_NONE;
    writes_nothing(test);
    fresh(test, 1)->word = RELDECL_NO_WORD;
    writes_nothing(test);
    fresh(test, 1)->word = RELDECL_WORDS;
    writes_nothing(test);
}

static void t_rows_that_do_not_fit_together_are_not_written(ctest_t *test) {
    fresh(test, 3)->word = RELDECL_NEW;
    writes_nothing(test);
    *fresh(test, 7) = decl.rows[4];
    writes_nothing(test);
    (void)fresh(test, 0);
    decl.count = RELDECL_ROWS + 1;
    writes_nothing(test);
    CHECK(test, !reldecl_write(NULL, &written.buf));
    CHECK(test, !reldecl_write(&decl, NULL));
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    core_str_t text = core_str_from_cstr(RELDECL_EXAMPLE);
    CHECK(test, reldecl_read(text, &decl, &why));
    (void)core_buf_init(&written.buf, written.room, text.len);
    CHECK(test, !reldecl_write(&decl, &written.buf));
    CHECK(test, core_buf_len(&written.buf) == 0 && !core_buf_overflow(&written.buf));
    (void)core_buf_init(&written.buf, written.room, text.len + 1u);
    CHECK(test, reldecl_write(&decl, &written.buf));
    CHECK_EQ_U64(test, core_buf_len(&written.buf), text.len);
    core_buf_put(&written.buf, "ab", 2);
    CHECK(test, core_buf_overflow(&written.buf) && !reldecl_write(&decl, &written.buf));
}

static void t_more_than_eight_kilobytes_are_not_written(ctest_t *test) {
    put_long_rows(LONG_ROWS);
    reldecl_kit_put(&given, "end\n");
    CHECK_EQ_U64(test, core_buf_len(&given.buf), LONG_ROWS * LONG_ROW_BYTES + 14);
    CHECK(test, reldecl_read(core_buf_str(&given.buf), &decl, &why));
    decl.rows[decl.count] = decl.rows[0];
    decl.count++;
    writes_nothing(test);
}

CTEST_SUITE("reldecl_write",
            {"every_row_of_the_example_comes_back_with_the_same_bytes", t_every_row_of_the_example_comes_back_with_the_same_bytes},
            {"numbers_come_back_in_their_usual_form", t_numbers_come_back_in_their_usual_form},
            {"eight_kilobytes_and_not_one_more", t_eight_kilobytes_and_not_one_more},
            {"a_row_filled_by_hand_is_read_back_before_it_counts", t_a_row_filled_by_hand_is_read_back_before_it_counts},
            {"a_name_with_a_space_is_not_written", t_a_name_with_a_space_is_not_written},
            {"a_value_outside_its_table_is_not_written", t_a_value_outside_its_table_is_not_written},
            {"rows_that_do_not_fit_together_are_not_written", t_rows_that_do_not_fit_together_are_not_written},
            {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was},
            {"more_than_eight_kilobytes_are_not_written", t_more_than_eight_kilobytes_are_not_written})
