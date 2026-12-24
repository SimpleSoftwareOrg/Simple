#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/screenframe/signs_real_json.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { REAL_NAME_BYTES = 6, REAL_LINE_BYTES = 4, REAL_ROOM_BYTES = 4096, REAL_ASCII_LAST = 0x7F, REAL_LETTER_A = 'A' };

static screenframe_signs real_signs;

static bool real_read(void) {
    return screenframe_kit_read(&real_signs, core_str_from_cstr((const char *)signs_real_json));
}

static screenframe_letters real_letters(const char *family, const char *weight) {
    return (screenframe_letters){.signs = &real_signs,
                                 .family = core_str_from_cstr(family),
                                 .weight = core_str_from_cstr(weight),
                                 .of_this_page = true,
                                 .as_they_stand = true};
}

static screenframe_showing real_judge(const char *text) {
    screenframe_letters letters = real_letters("noto", "regular");
    return screenframe_judge(&letters, core_str_from_cstr(text));
}

static const char *real_piece(const char *words, uint32_t line, uint32_t piece) {
    static char bytes[REAL_ROOM_BYTES];
    static screenframe_part part;
    core_buf_t room;
    screenframe_text text = {.words = core_str_from_cstr(words), .letters = real_letters("noto", "regular"), .line = line, .part = 1};
    if (!core_buf_init(&room, bytes, sizeof bytes) || !screenframe_text_part(&text, &room, &part)) return "refused";
    return screenframe_kit_piece(&part, piece);
}

static size_t real_utf8(uint64_t point, unsigned char bytes[REAL_LINE_BYTES]) {
    size_t count = point < UNICODE_SUPPLEMENTARY_FIRST ? 3 : 4;
    if (point < UTF8_TWO_BYTE_LIMIT) count = 2;
    for (size_t index = count - 1; index > 0; index--) {
        bytes[index] = (unsigned char)(UTF8_CONTINUATION | (point & UTF8_CONTINUATION_MASK));
        point >>= UTF8_CONTINUATION_BITS;
    }
    bytes[0] = (unsigned char)(point | (0xF00u >> count));
    return count;
}

static void t_the_file_is_the_one_its_name_says(ctest_t *test) {
    static const uint8_t name[REAL_NAME_BYTES] = {0xb9, 0x35, 0xcb, 0x06, 0x17, 0xff};
    uint8_t hash[SHA256_BYTES] = {0};
    CHECK(test, sha256_of(signs_real_json, strlen((const char *)signs_real_json), hash));
    CHECK_EQ_MEM(test, hash, sizeof name, name, sizeof name);
}

static void t_the_file_is_read_whole(ctest_t *test) {
    CHECK(test, real_read());
    CHECK_EQ_U64(test, real_signs.face_count, 4);
    CHECK_EQ_U64(test, real_signs.span_count, 23 + 23 + 25 + 25);
    CHECK_EQ_U64(test, real_signs.width_count, 750 + 750 + 752 + 752);
    CHECK_EQ_U64(test, real_signs.blank_count, 13);
    CHECK_EQ_U64(test, real_signs.space_count, 5);
}

static void t_both_weights_of_the_page_are_there(ctest_t *test) {
    CHECK(test, real_read());
    screenframe_letters regular = real_letters("noto", "regular");
    screenframe_letters strong = real_letters("noto", "semibold");
    screenframe_letters neither = real_letters("noto", "medium");
    CHECK(test, screenframe_letters_known(&regular));
    CHECK(test, screenframe_letters_known(&strong));
    CHECK(test, !screenframe_letters_known(&neither));
}

static void t_kerning_and_rounding_are_in_the_width(ctest_t *test) {
    CHECK(test, real_read());
    const screenframe_face *face = &real_signs.faces[0];
    const screenframe_span *span = &real_signs.spans[face->span_start];
    CHECK_EQ_U64(test, span->first, ' ');
    CHECK_EQ_U64(test, real_signs.widths[span->start + REAL_LETTER_A - span->first], 6390 + 500 + 20);
}

static void t_ordinary_posts_can_be_shown(ctest_t *test) {
    CHECK(test, real_read());
    CHECK_EQ_U64(test, real_judge("Lantern Night \u2013 doors at 22:00, \u20ac15 \u2022 \u201ccash only\u201d\u2026"), SCREENFRAME_SHOWN);
    CHECK_EQ_U64(test, real_judge("\u0424\u0435\u043d\u0435\u0440\u0438, \u0432\u0445\u043e\u0434 \u2116 2"), SCREENFRAME_SHOWN);
    CHECK_EQ_U64(test, real_judge("thin\u202fspace"), SCREENFRAME_SHOWN);
}

static void t_what_the_fonts_lack_cannot_be_shown(ctest_t *test) {
    static const char *const texts[] = {"\u2192", "\u2714", "\u2605", "\u2139", "\U0001f389", "\u2764\ufe0f",
                                        "1\ufe0f\u20e3", "e\u0301", "\ufffd", "a\tb", "a\r\nb"};
    CHECK(test, real_read());
    for (size_t index = 0; index < sizeof texts / sizeof *texts; index++) CHECK_EQ_U64(test, real_judge(texts[index]), SCREENFRAME_CANNOT);
}

static void t_marks_arrive_sign_for_sign(ctest_t *test) {
    static const char *const texts[] = {"#Lantern",
                                        "# Friday",
                                        "###### Friday",
                                        "*bold* **bold** _low_ __low__",
                                        "* a star",
                                        "- a line",
                                        "+ a plus",
                                        "1. first",
                                        "> said",
                                        "`code` ~~gone~~",
                                        "[here](https://example.com/a_b_c)",
                                        "![picture](x.png)",
                                        "<b>tag</b> &amp; \\*",
                                        "---",
                                        "| a | b |",
                                        "# one\n- two\n* three\n> four\n    five"};
    CHECK(test, real_read());
    for (size_t index = 0; index < sizeof texts / sizeof *texts; index++) CHECK_EQ_STR(test, real_piece(texts[index], 80, 0), texts[index]);
}

static void t_a_mark_at_the_start_of_a_piece_arrives(ctest_t *test) {
    static const char lines[] = "- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n- a\n# Friday";
    static const char words[] = "mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm "
                                "mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm mmmmm # 5 m";
    CHECK(test, real_read());
    CHECK_EQ_STR(test, real_piece(lines, SCREENFRAME_LINE_MOST, 1), "# Friday");
    CHECK_EQ_STR(test, real_piece(words, SCREENFRAME_LINE_LEAST, 1), "# 5 m");
}

static void t_a_page_that_reads_marks_shows_nothing(ctest_t *test) {
    CHECK(test, real_read());
    screenframe_letters letters = real_letters("noto", "regular");
    letters.as_they_stand = false;
    CHECK(test, !screenframe_letters_known(&letters));
    CHECK_EQ_U64(test, screenframe_judge(&letters, core_str_from_cstr("# Friday")), SCREENFRAME_CANNOT);
    CHECK_EQ_U64(test, screenframe_judge(&letters, core_str_from_cstr("Friday")), SCREENFRAME_CANNOT);
}

static void t_the_soft_hyphen_is_hidden_by_our_own_rule(ctest_t *test) {
    CHECK(test, real_read());
    CHECK_EQ_U64(test, real_judge("soft\u00adhyphen"), SCREENFRAME_HIDDEN);
}

static void t_all_that_draws_nothing_is_hidden_by_our_own_rule(ctest_t *test) {
    uint32_t looked = 0;
    CHECK(test, real_read());
    for (uint32_t index = 0; index < real_signs.blank_count; index++) {
        for (uint64_t point = real_signs.blanks[index].first; point <= real_signs.blanks[index].last; point++) {
            unsigned char bytes[REAL_LINE_BYTES] = {0};
            if (point <= REAL_ASCII_LAST) continue;
            CHECK(test, json_utf8_hidden(bytes, real_utf8(point, bytes)));
            looked++;
        }
    }
    CHECK_EQ_U64(test, looked, 421);
}

CTEST_SUITE("screenframe_real", {"the_file_is_the_one_its_name_says", t_the_file_is_the_one_its_name_says},
            {"the_file_is_read_whole", t_the_file_is_read_whole},
            {"both_weights_of_the_page_are_there", t_both_weights_of_the_page_are_there},
            {"kerning_and_rounding_are_in_the_width", t_kerning_and_rounding_are_in_the_width},
            {"ordinary_posts_can_be_shown", t_ordinary_posts_can_be_shown},
            {"what_the_fonts_lack_cannot_be_shown", t_what_the_fonts_lack_cannot_be_shown},
            {"marks_arrive_sign_for_sign", t_marks_arrive_sign_for_sign},
            {"a_mark_at_the_start_of_a_piece_arrives", t_a_mark_at_the_start_of_a_piece_arrives},
            {"a_page_that_reads_marks_shows_nothing", t_a_page_that_reads_marks_shows_nothing},
            {"the_soft_hyphen_is_hidden_by_our_own_rule", t_the_soft_hyphen_is_hidden_by_our_own_rule},
            {"all_that_draws_nothing_is_hidden_by_our_own_rule", t_all_that_draws_nothing_is_hidden_by_our_own_rule})
