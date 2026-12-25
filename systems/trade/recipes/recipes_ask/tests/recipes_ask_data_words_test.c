#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { WORDS_TAIL_BYTES = 1024, WORDS_TEXT_BYTES = 256, WORDS_SUMMARY_CAP = 201 };

static unsigned char words_tail[WORDS_TAIL_BYTES];
static char words_rendered[WORDS_TEXT_BYTES];
static char words_buf_text[WORDS_TEXT_BYTES];
static char words_summary_text[WORDS_SUMMARY_CAP];

static void recipes_ask_words_fill_amount(rows *builder, const void *subject) {
    const int64_t *value = subject;
    rows_begin(builder, RECIPES_ASK_SHAPE_LINE);
    recipes_ask_amount(builder, *value);
}

static bool recipes_ask_words_amount_matches(int64_t milli) {
    rows_reply reply = {.fill = recipes_ask_words_fill_amount, .subject = &milli};
    call_reply fixed = {0};
    core_buf_t render_buf;
    core_buf_t data_buf;
    uint32_t bytes = rows_prepare(&reply, 1u, &fixed);
    if (fixed.overflow != 0u || bytes > WORDS_TAIL_BYTES) return false;
    rows_fill(&reply, words_tail, bytes);
    if (!core_buf_init(&render_buf, words_rendered, sizeof words_rendered)) return false;
    if (rows_render(words_tail, bytes, &render_buf) != ROWS_RENDERED) return false;
    if (!core_buf_init(&data_buf, words_buf_text, sizeof words_buf_text)) return false;
    recipes_ask_data_put_amount(&data_buf, milli);
    return core_str_eq(core_buf_str(&render_buf), core_buf_str(&data_buf));
}

static void recipes_ask_words_amounts_match_text(ctest_t *test) {
    static const int64_t samples[] = {
        0, 1, 9, 10, 99, 100, 125, 250, 500, 999, 1000, 1001, 1010, 1100, 1500, 2500, 40000,
        700000, 1000000, 10000000, 100000000, -1, -10, -100, -125, -500, -1000, -1001, -1250,
        -40000, -10000000, INT64_MAX, INT64_MIN
    };
    char text[WORDS_TEXT_BYTES];
    core_buf_t buf;
    for (size_t index = 0; index < sizeof samples / sizeof samples[0]; index++) {
        CHECK(test, recipes_ask_words_amount_matches(samples[index]));
    }
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_amount(&buf, 40000);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "40");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_amount(&buf, 2500);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "2.5");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_amount(&buf, 125);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "0.125");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_amount(&buf, 1);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "0.001");
}

static void recipes_ask_words_units(ctest_t *test) {
    char text[WORDS_TEXT_BYTES];
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_unit(&buf, RECIPES_UNIT_PIECE, 1000);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), " piece");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_unit(&buf, RECIPES_UNIT_PIECE, 1001);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), " pieces");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_unit(&buf, RECIPES_UNIT_PIECE, 500);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), " pieces");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_unit(&buf, RECIPES_UNIT_ML, 1000);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), " ml");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_unit(&buf, 0, 1000);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "");
}

static void recipes_ask_words_sizes(ctest_t *test) {
    char text[WORDS_TEXT_BYTES];
    core_buf_t buf;
    trade_drain_size bottle = {.unit = RECIPES_UNIT_ML, .size_milli = 700000};
    trade_drain_size pack_one = {.unit = RECIPES_UNIT_PIECE, .size_milli = 1000};
    trade_drain_size pack_many = {.unit = RECIPES_UNIT_PIECE, .size_milli = 24000};
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_size(&buf, &bottle);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "bottle 700 ml");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_size(&buf, &pack_one);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "pack 1 piece");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_size(&buf, &pack_many);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "pack 24 pieces");
    CHECK(test, core_buf_init(&buf, text, sizeof text));
    recipes_ask_data_put_size(&buf, NULL);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "no size");
}

static void recipes_ask_words_fill_repeat(char *out, size_t count, char byte) {
    memset(out, byte, count);
    out[count] = 0;
}

static void recipes_ask_words_summary_200_and_201(ctest_t *test) {
    static char part_one[120];
    static char part_two[120];
    static char expected[WORDS_SUMMARY_CAP];
    recipes_ask_summary_buf summary;
    core_str_t result;
    recipes_ask_words_fill_repeat(part_one, 100, 'a');
    recipes_ask_words_fill_repeat(part_two, 98, 'b');
    recipes_ask_data_summary_start(&summary, words_summary_text, sizeof words_summary_text);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr(part_one), true);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr(part_two), false);
    result = recipes_ask_data_summary_finish(&summary);
    CHECK_EQ_U64(test, result.len, 200);
    memcpy(expected, part_one, 100);
    memcpy(expected + 100, ", ", 2);
    memcpy(expected + 102, part_two, 98);
    CHECK_EQ_MEM(test, result.ptr, result.len, expected, 200);
    recipes_ask_words_fill_repeat(part_two, 99, 'b');
    recipes_ask_data_summary_start(&summary, words_summary_text, sizeof words_summary_text);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr(part_one), true);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr(part_two), false);
    result = recipes_ask_data_summary_finish(&summary);
    CHECK_EQ_U64(test, result.len, 104);
    memcpy(expected, part_one, 100);
    memcpy(expected + 100, " ...", 4);
    CHECK_EQ_MEM(test, result.ptr, result.len, expected, 104);
}

static void recipes_ask_words_summary_whole_parts(ctest_t *test) {
    static char part_one[120];
    static char part_two[120];
    static char expected[WORDS_SUMMARY_CAP];
    recipes_ask_summary_buf summary;
    core_str_t result;
    recipes_ask_words_fill_repeat(part_one, 100, 'x');
    recipes_ask_words_fill_repeat(part_two, 94, 'y');
    recipes_ask_data_summary_start(&summary, words_summary_text, sizeof words_summary_text);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr(part_one), true);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr(part_two), false);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr("zzz"), false);
    result = recipes_ask_data_summary_finish(&summary);
    CHECK_EQ_U64(test, result.len, 200);
    memcpy(expected, part_one, 100);
    memcpy(expected + 100, ", ", 2);
    memcpy(expected + 102, part_two, 94);
    memcpy(expected + 196, " ...", 4);
    CHECK_EQ_MEM(test, result.ptr, result.len, expected, 200);
}

static void recipes_ask_words_summary_single_long_utf8(ctest_t *test) {
    static char cyrillic[210];
    static char expected[WORDS_SUMMARY_CAP];
    recipes_ask_summary_buf summary;
    core_str_t result;
    cyrillic[0] = 'A';
    for (size_t index = 1; index < 201; index += 2) {
        cyrillic[index] = (char)0xD0;
        cyrillic[index + 1] = (char)0x96;
    }
    cyrillic[201] = 0;
    recipes_ask_data_summary_start(&summary, words_summary_text, sizeof words_summary_text);
    recipes_ask_data_summary_add(&summary, (core_str_t){cyrillic, 201}, true);
    result = recipes_ask_data_summary_finish(&summary);
    CHECK_EQ_U64(test, result.len, 199);
    memcpy(expected, cyrillic, 195);
    memcpy(expected + 195, " ...", 4);
    CHECK_EQ_MEM(test, result.ptr, result.len, expected, 199);
    recipes_ask_data_summary_start(&summary, words_summary_text, sizeof words_summary_text);
    recipes_ask_data_summary_add(&summary, (core_str_t){cyrillic, 198}, true);
    recipes_ask_data_summary_add(&summary, core_str_from_cstr("more"), false);
    result = recipes_ask_data_summary_finish(&summary);
    CHECK_EQ_U64(test, result.len, 199);
    CHECK_EQ_MEM(test, result.ptr, result.len, expected, 199);
}

static void recipes_ask_words_utf8_cut_hostile(ctest_t *test) {
    static char continuations[201];
    static const char three_bytes[] = "\xE2\x82\xAC\xE2\x82\xAC";
    memset(continuations, 0x80, sizeof continuations);
    CHECK_EQ_U64(test, recipes_ask_data_utf8_cut((core_str_t){continuations, 201}, 196), 0);
    CHECK_EQ_U64(test, recipes_ask_data_utf8_cut((core_str_t){three_bytes, 6}, 5), 3);
    CHECK_EQ_U64(test, recipes_ask_data_utf8_cut((core_str_t){three_bytes, 6}, 4), 3);
    CHECK_EQ_U64(test, recipes_ask_data_utf8_cut((core_str_t){three_bytes, 6}, 3), 3);
    CHECK_EQ_U64(test, recipes_ask_data_utf8_cut((core_str_t){three_bytes, 6}, 6), 6);
}

CTEST_SUITE("recipes_ask_data_words",
            {"amounts_match_text", recipes_ask_words_amounts_match_text},
            {"units", recipes_ask_words_units},
            {"sizes", recipes_ask_words_sizes},
            {"summary_200_and_201", recipes_ask_words_summary_200_and_201},
            {"summary_whole_parts", recipes_ask_words_summary_whole_parts},
            {"summary_single_long_utf8", recipes_ask_words_summary_single_long_utf8},
            {"utf8_cut_hostile", recipes_ask_words_utf8_cut_hostile})
