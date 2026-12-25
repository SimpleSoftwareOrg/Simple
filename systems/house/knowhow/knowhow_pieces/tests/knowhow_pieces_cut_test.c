#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

static char knowhow_pieces_cut_buf[2048];

static void knowhow_pieces_test_800_and_801(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_cut_buf, 'a', 801);
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 800});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, !piece.continued);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 801});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, !piece.continued);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 800);
    CHECK_EQ_U64(test, piece.bytes, 1);
    CHECK(test, piece.continued);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_sentence_end_at_800_and_801(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_cut_buf, 'a', 804);
    knowhow_pieces_cut_buf[799] = '.';
    knowhow_pieces_cut_buf[800] = ' ';
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 804});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 801);
    CHECK_EQ_U64(test, piece.bytes, 3);
    CHECK(test, piece.continued);
    memset(knowhow_pieces_cut_buf, 'a', 804);
    knowhow_pieces_cut_buf[800] = '.';
    knowhow_pieces_cut_buf[801] = ' ';
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 804});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 800);
    CHECK_EQ_U64(test, piece.bytes, 4);
}

static void knowhow_pieces_test_bang_and_question_and_decimal(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_cut_buf, 'a', 820);
    knowhow_pieces_cut_buf[500] = '!';
    knowhow_pieces_cut_buf[501] = ' ';
    knowhow_pieces_cut_buf[600] = '3';
    knowhow_pieces_cut_buf[601] = '.';
    knowhow_pieces_cut_buf[602] = '5';
    knowhow_pieces_cut_buf[700] = ' ';
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 820});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 501);
    knowhow_pieces_cut_buf[500] = '?';
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 820});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 501);
    knowhow_pieces_cut_buf[500] = 'a';
    knowhow_pieces_cut_buf[501] = 'a';
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 820});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 700);
}

static void knowhow_pieces_test_blank_cut_and_trim(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_cut_buf, 'a', 820);
    knowhow_pieces_cut_buf[798] = ' ';
    knowhow_pieces_cut_buf[799] = ' ';
    knowhow_pieces_cut_buf[800] = ' ';
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 820});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 798);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 801);
    CHECK_EQ_U64(test, piece.bytes, 19);
    CHECK(test, piece.continued);
}

static void knowhow_pieces_test_long_word_2000(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_cut_buf, 'x', 2000);
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 2000});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 0);
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, !piece.continued);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 800);
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, piece.continued);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 1600);
    CHECK_EQ_U64(test, piece.bytes, 400);
    CHECK(test, piece.continued);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_cut_check_utf8(ctest_t *test, const unsigned char *seq, size_t seq_len) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    for (size_t offset = 0; offset < seq_len; offset++) {
        size_t pos = 800 - offset;
        memset(knowhow_pieces_cut_buf, 'a', 820);
        memcpy(knowhow_pieces_cut_buf + pos, seq, seq_len);
        knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 820});
        CHECK(test, knowhow_pieces_next(&walk, &piece));
        CHECK_EQ_U64(test, piece.bytes, offset == 0 ? 800 : pos);
        CHECK(test, knowhow_pieces_next(&walk, &piece));
        CHECK_EQ_U64(test, piece.start, offset == 0 ? 800 : pos);
        CHECK(test, piece.continued);
    }
}

static void knowhow_pieces_test_utf8_borders_across_800(ctest_t *test) {
    const unsigned char two[2] = {0xC3, 0xA9};
    const unsigned char three[3] = {0xE2, 0x82, 0xAC};
    const unsigned char four[4] = {0xF0, 0x9F, 0x98, 0x80};
    knowhow_pieces_cut_check_utf8(test, two, sizeof two);
    knowhow_pieces_cut_check_utf8(test, three, sizeof three);
    knowhow_pieces_cut_check_utf8(test, four, sizeof four);
}

static void knowhow_pieces_test_invalid_cont_2000(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_cut_buf, 0x80, 2000);
    knowhow_pieces_open(&walk, empty, (core_str_t){knowhow_pieces_cut_buf, 2000});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 800);
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 1600);
    CHECK_EQ_U64(test, piece.bytes, 400);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_cut_check_continued(ctest_t *test, core_str_t steps, core_str_t body,
                                               knowhow_piece expected) {
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, steps, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.kind, expected.kind);
    CHECK_EQ_U64(test, piece.number, expected.number);
    CHECK_EQ_U64(test, piece.bytes, 800);
    CHECK(test, !piece.continued);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.kind, expected.kind);
    CHECK_EQ_U64(test, piece.number, expected.number);
    CHECK_EQ_U64(test, piece.bytes, 20);
    CHECK(test, piece.continued);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_continued_keeps_kind_and_number(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    memset(knowhow_pieces_cut_buf, 's', 820);
    knowhow_piece step_exp = {.kind = KNOWHOW_PIECE_STEP, .number = 1};
    knowhow_pieces_cut_check_continued(test, (core_str_t){knowhow_pieces_cut_buf, 820}, empty, step_exp);
    memcpy(knowhow_pieces_cut_buf, "## ", 3);
    memset(knowhow_pieces_cut_buf + 3, 'h', 820);
    knowhow_piece head_exp = {.kind = KNOWHOW_PIECE_HEADING, .number = 0};
    knowhow_pieces_cut_check_continued(test, empty, (core_str_t){knowhow_pieces_cut_buf, 823}, head_exp);
    memcpy(knowhow_pieces_cut_buf, "42. ", 4);
    memset(knowhow_pieces_cut_buf + 4, 'p', 820);
    knowhow_piece point_exp = {.kind = KNOWHOW_PIECE_POINT, .number = 42};
    knowhow_pieces_cut_check_continued(test, empty, (core_str_t){knowhow_pieces_cut_buf, 824}, point_exp);
}

CTEST_SUITE(
    "knowhow_pieces_cut",
    {"edge_800_and_801", knowhow_pieces_test_800_and_801},
    {"sentence_end_at_800_and_801", knowhow_pieces_test_sentence_end_at_800_and_801},
    {"bang_and_question_and_decimal", knowhow_pieces_test_bang_and_question_and_decimal},
    {"blank_cut_and_trim", knowhow_pieces_test_blank_cut_and_trim},
    {"long_word_2000", knowhow_pieces_test_long_word_2000},
    {"utf8_borders_across_800", knowhow_pieces_test_utf8_borders_across_800},
    {"invalid_cont_2000", knowhow_pieces_test_invalid_cont_2000},
    {"continued_keeps_kind_and_number", knowhow_pieces_test_continued_keeps_kind_and_number})
