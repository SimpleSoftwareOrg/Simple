#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

static char knowhow_pieces_walk_big[1048578];

static core_str_t knowhow_pieces_walk_str(const char *text) {
    return (core_str_t){text, strlen(text)};
}

typedef struct knowhow_pieces_expect_row {
    const char *text;
    uint16_t number;
    uint8_t kind;
    uint8_t reserved[5];
} knowhow_pieces_expect_row;

static void knowhow_pieces_walk_expect(ctest_t *test, core_str_t source, const knowhow_piece *piece,
                                       knowhow_pieces_expect_row row) {
    CHECK_EQ_U64(test, piece->kind, row.kind);
    CHECK_EQ_U64(test, piece->number, row.number);
    CHECK(test, !piece->continued);
    CHECK_EQ_MEM(test, source.ptr + piece->start, piece->bytes, row.text, strlen(row.text));
}

static void knowhow_pieces_test_struct_size(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(knowhow_piece), 16);
}

static void knowhow_pieces_test_steps_order_and_numbers(ctest_t *test) {
    core_str_t steps = knowhow_pieces_walk_str("  first  \r\n\r\n   \t \n- look\n# not heading\n");
    core_str_t body = knowhow_pieces_walk_str("after");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, steps, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, steps, &piece, (knowhow_pieces_expect_row){"first", 1, KNOWHOW_PIECE_STEP, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, steps, &piece, (knowhow_pieces_expect_row){"- look", 2, KNOWHOW_PIECE_STEP, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, steps, &piece, (knowhow_pieces_expect_row){"# not heading", 3, KNOWHOW_PIECE_STEP, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"after", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
    CHECK(test, !knowhow_pieces_cut(&walk));
}

static void knowhow_pieces_test_steps_only_blanks(ctest_t *test) {
    core_str_t steps = knowhow_pieces_walk_str("   \t\r\n  \n\r\n");
    core_str_t body = knowhow_pieces_walk_str("plain");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, steps, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"plain", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_no_steps_and_null_empty(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece sentinel = {.start = 77, .bytes = 9, .number = 4, .kind = 2, .continued = true};
    knowhow_piece piece = sentinel;
    knowhow_pieces_open(&walk, empty, empty);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.start, 77);
    CHECK_EQ_U64(test, piece.bytes, 9);
    CHECK_EQ_U64(test, piece.number, 4);
    CHECK_EQ_U64(test, piece.kind, 2);
    CHECK(test, piece.continued);
    CHECK(test, !knowhow_pieces_cut(&walk));
}

static void knowhow_pieces_test_heading_and_near_misses(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    core_str_t body = knowhow_pieces_walk_str("###### six\n####### seven\n#nospace\n#\n# \n##   \n");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, empty, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"six", 0, KNOWHOW_PIECE_HEADING, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"####### seven\n#nospace\n#", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_points_and_near_misses(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    core_str_t body = knowhow_pieces_walk_str("  - dash\n* star\n+ plus\n0012. dozen\n12345. five\n1) paren\n1.tight\n");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, empty, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"dash", 0, KNOWHOW_PIECE_POINT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"star", 0, KNOWHOW_PIECE_POINT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"plus", 0, KNOWHOW_PIECE_POINT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"dozen", 12, KNOWHOW_PIECE_POINT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"12345. five\n1) paren\n1.tight", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_dash_and_rule_variants(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    core_str_t body = knowhow_pieces_walk_str("- \n-\n--\n---\n----\n--- a\n");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, empty, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"-\n--", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"--- a", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_text_runs_and_breaks(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    core_str_t body = knowhow_pieces_walk_str("one\ntwo\nthree\n# title\nalpha\n   \nbeta\n---\ngamma");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, empty, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"one\ntwo\nthree", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"title", 0, KNOWHOW_PIECE_HEADING, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"alpha", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"beta", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"gamma", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_walk_fill_lines(size_t count) {
    size_t pos = 0;
    for (size_t index = 0; index < count; index++) {
        knowhow_pieces_walk_big[pos] = '-';
        knowhow_pieces_walk_big[pos + 1] = ' ';
        knowhow_pieces_walk_big[pos + 2] = 'a';
        knowhow_pieces_walk_big[pos + 3] = '\n';
        pos += 4;
    }
}

static void knowhow_pieces_test_limit_4095_4096_4097(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    size_t counts[3] = {4095, 4096, 4097};
    size_t expected[3] = {4095, 4096, 4096};
    bool expect_cut[3] = {false, false, true};
    for (size_t case_idx = 0; case_idx < 3; case_idx++) {
        knowhow_pieces_walk_fill_lines(counts[case_idx]);
        core_str_t body = {knowhow_pieces_walk_big, counts[case_idx] * 4};
        size_t seen = 0;
        knowhow_pieces_open(&walk, empty, body);
        while (knowhow_pieces_next(&walk, &piece)) {
            seen++;
        }
        CHECK_EQ_U64(test, seen, expected[case_idx]);
        CHECK_EQ_U64(test, knowhow_pieces_cut(&walk) ? 1 : 0, expect_cut[case_idx] ? 1 : 0);
    }
}

static void knowhow_pieces_test_text_size_limit(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    memset(knowhow_pieces_walk_big, 'a', 1048577);
    core_str_t edge = {knowhow_pieces_walk_big, 1048576};
    core_str_t over = {knowhow_pieces_walk_big, 1048577};
    knowhow_pieces_open(&walk, empty, edge);
    CHECK(test, !knowhow_pieces_cut(&walk));
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.bytes, 800);
    knowhow_pieces_open(&walk, empty, over);
    CHECK(test, knowhow_pieces_cut(&walk));
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_open(&walk, over, empty);
    CHECK(test, knowhow_pieces_cut(&walk));
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_calls_after_end_keep_piece(ctest_t *test) {
    core_str_t empty = {NULL, 0};
    core_str_t body = knowhow_pieces_walk_str("only");
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, empty, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"only", 0, KNOWHOW_PIECE_TEXT, {0}});
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
    knowhow_pieces_walk_expect(test, body, &piece, (knowhow_pieces_expect_row){"only", 0, KNOWHOW_PIECE_TEXT, {0}});
}

static void knowhow_pieces_test_hostile_bytes(ctest_t *test) {
    const unsigned char raw[5] = {0x00, 0x01, 'a', 0xFF, 'z'};
    core_str_t empty = {NULL, 0};
    core_str_t body = {(const char *)raw, sizeof raw};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, empty, body);
    CHECK(test, knowhow_pieces_next(&walk, &piece));
    CHECK_EQ_U64(test, piece.kind, KNOWHOW_PIECE_TEXT);
    CHECK_EQ_MEM(test, body.ptr + piece.start, piece.bytes, raw, sizeof raw);
    CHECK(test, !knowhow_pieces_next(&walk, &piece));
}

static void knowhow_pieces_test_megabyte_linear(ctest_t *test) {
    const unsigned char fills[4] = {' ', '#', '\n', 'a'};
    core_str_t empty = {NULL, 0};
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    for (size_t index = 0; index < 4; index++) {
        memset(knowhow_pieces_walk_big, (int)fills[index], 1048576);
        core_str_t body = {knowhow_pieces_walk_big, 1048576};
        size_t seen = 0;
        knowhow_pieces_open(&walk, empty, body);
        while (knowhow_pieces_next(&walk, &piece)) {
            seen++;
        }
        if (fills[index] == ' ' || fills[index] == '\n') {
            CHECK_EQ_U64(test, seen, 0);
        } else {
            CHECK_EQ_U64(test, seen, 1311);
        }
        CHECK(test, !knowhow_pieces_cut(&walk));
    }
}

CTEST_SUITE(
    "knowhow_pieces_walk",
    {"struct_size", knowhow_pieces_test_struct_size},
    {"steps_order_and_numbers", knowhow_pieces_test_steps_order_and_numbers},
    {"steps_only_blanks", knowhow_pieces_test_steps_only_blanks},
    {"no_steps_and_null_empty", knowhow_pieces_test_no_steps_and_null_empty},
    {"heading_and_near_misses", knowhow_pieces_test_heading_and_near_misses},
    {"points_and_near_misses", knowhow_pieces_test_points_and_near_misses},
    {"dash_and_rule_variants", knowhow_pieces_test_dash_and_rule_variants},
    {"text_runs_and_breaks", knowhow_pieces_test_text_runs_and_breaks},
    {"limit_4095_4096_4097", knowhow_pieces_test_limit_4095_4096_4097},
    {"text_size_limit", knowhow_pieces_test_text_size_limit},
    {"calls_after_end_keep_piece", knowhow_pieces_test_calls_after_end_keep_piece},
    {"hostile_bytes", knowhow_pieces_test_hostile_bytes},
    {"megabyte_linear", knowhow_pieces_test_megabyte_linear})
