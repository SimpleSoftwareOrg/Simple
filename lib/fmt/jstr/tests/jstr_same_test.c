#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jstr/tests/jstr_judge.h"

enum { SAME_MARK = 4660, SAME_LONGEST = 64, SAME_BYTES = 256, SAME_VERY_LONG = 70000, SAME_MADE = 20000, SAME_PIECES = 12, SAME_FILL = 165 };

typedef struct same_answer {
    jstr_result_t result;
    jstr_err_t error;
} same_answer;

typedef struct same_input {
    const char *bytes;
    size_t length;
    size_t start;
    size_t max;
} same_input;

typedef struct same_piece {
    const char *bytes;
    size_t length;
} same_piece;

#define PIECE(text) {text, sizeof(text) - 1}

static const same_piece same_pieces[] = {
    PIECE("a"), PIECE("word and more words"), PIECE(" "), PIECE("\x7f"), PIECE("{[:,]}"), PIECE("\""), PIECE("\\\""), PIECE("\\\\"), PIECE("\\/"),
    PIECE("\\n"), PIECE("\\u0041"), PIECE("\\u0000"), PIECE("\\u00e9"), PIECE("\\u20AC"), PIECE("\\ud83d\\ude00"), PIECE("\\ud83d"),
    PIECE("\\ude00"), PIECE("\\u12"), PIECE("\\x"), PIECE("\\"), PIECE("\xd0\x96\xd0\xb0\xd0\xb1\xd0\xb0"), PIECE("\xe2\x82\xac"),
    PIECE("\xf0\x9f\x98\x80"), PIECE("\xd0"), PIECE("\xe2\x82"), PIECE("\xc0\x80"), PIECE("\xed\xa0\x80"), PIECE("\xf4\x90\x80\x80"),
    PIECE("\x80"), PIECE("\xff"), PIECE("\n"), PIECE("\x1f"), PIECE("\0")};

static same_answer same_ours(const same_input *input, const unsigned char *bytes, char *into) {
    same_answer answer = {.result = {.end = SAME_MARK, .out_len = SAME_MARK, .err = SAME_MARK}};
    jstr_span_t span = {.s = bytes, .n = input->length};
    answer.error = jstr_decode(span, input->start, input->max, (jstr_output_t){into, &answer.result});
    return answer;
}

static same_answer same_judged(const same_input *input, const unsigned char *bytes, char *into) {
    same_answer answer = {.result = {.end = SAME_MARK, .out_len = SAME_MARK, .err = SAME_MARK}};
    jstr_judge_ask ask = {.in = {.s = bytes, .n = input->length}, .start = input->start, .max = input->max, .dst = into};
    answer.error = jstr_judge_decode(&ask, &answer.result);
    return answer;
}

static bool same_answers(const same_answer *one, const same_answer *two) {
    return one->error == two->error && one->result.end == two->result.end && one->result.out_len == two->result.out_len && one->result.err == two->result.err;
}

static bool same_written(const same_input *input, const unsigned char *bytes, size_t length) {
    char *ours = malloc(length + 1);
    char *judged = malloc(length + 1);
    bool same = ours != NULL && judged != NULL;
    if (same) {
        memset(ours, SAME_FILL, length + 1);
        memset(judged, SAME_FILL, length + 1);
        same_answer one = same_ours(input, bytes, ours);
        same_answer two = same_judged(input, bytes, judged);
        same = same_answers(&one, &two) && memcmp(ours, judged, length + 1) == 0;
    }
    free(ours);
    free(judged);
    return same;
}

static bool same_input_decodes(const same_input *input) {
    unsigned char *bytes = malloc(input->length);
    if (bytes == NULL) return false;
    memcpy(bytes, input->bytes, input->length);
    same_answer one = same_ours(input, bytes, NULL);
    same_answer two = same_judged(input, bytes, NULL);
    bool same = same_answers(&one, &two) && same_written(input, bytes, input->length);
    free(bytes);
    return same;
}

static bool same_at_each_limit(same_input input) {
    static const size_t around[] = {0, 1, 2, 3, 4, SAME_BYTES};
    for (size_t index = 0; index < sizeof around / sizeof *around; index++) {
        input.max = input.length < around[index] ? 0 : input.length - around[index];
        if (!same_input_decodes(&input)) return false;
    }
    input.max = SIZE_MAX;
    return same_input_decodes(&input);
}

static void same_plain(char *text, size_t length) {
    text[0] = '"';
    for (size_t index = 1; index <= length; index++) text[index] = (char)('a' + index % 26);
    text[length + 1] = '"';
}

static void t_every_length_with_and_without_its_end(ctest_t *test) {
    char text[SAME_LONGEST + 2];
    for (size_t length = 0; length <= SAME_LONGEST; length++) {
        same_plain(text, length);
        for (size_t cut = 1; cut <= length + 2; cut++) CHECK(test, same_at_each_limit((same_input){.bytes = text, .length = cut}));
    }
}

static bool same_with_every_byte(char *text, size_t length, size_t place) {
    bool same = true;
    for (unsigned byte = 0; byte < SAME_BYTES; byte++) {
        text[place] = (char)byte;
        same = same && same_input_decodes(&(same_input){.bytes = text, .length = length + 2, .max = length});
        same = same && same_input_decodes(&(same_input){.bytes = text, .length = length + 2, .max = place});
        same = same && same_input_decodes(&(same_input){.bytes = text, .length = place + 1, .max = SIZE_MAX});
    }
    return same;
}

static void t_every_byte_at_every_place(ctest_t *test) {
    static const size_t lengths[] = {1, 2, 3, 7, 8, 9, 15, 16, 17, 33, SAME_LONGEST};
    char text[SAME_LONGEST + 2];
    for (size_t index = 0; index < sizeof lengths / sizeof *lengths; index++) {
        for (size_t place = 1; place <= lengths[index]; place++) {
            same_plain(text, lengths[index]);
            CHECK(test, same_with_every_byte(text, lengths[index], place));
        }
    }
}

static void t_a_start_at_the_end_or_past_it(ctest_t *test) {
    char text[SAME_LONGEST + 2];
    same_plain(text, SAME_LONGEST);
    for (size_t start = 0; start <= SAME_LONGEST; start++) {
        CHECK(test, same_input_decodes(&(same_input){.bytes = text, .length = SAME_LONGEST / 2, .start = start, .max = SIZE_MAX}));
    }
}

static uint32_t same_drawn(uint32_t *state, uint32_t most) {
    *state = *state * 1664525U + 1013904223U;
    return (*state >> 16) % most;
}

static size_t same_made(char *text, uint32_t *state) {
    size_t length = 0;
    uint32_t count = same_drawn(state, SAME_PIECES);
    text[length++] = '"';
    for (uint32_t index = 0; index < count; index++) {
        const same_piece *piece = &same_pieces[same_drawn(state, sizeof same_pieces / sizeof *same_pieces)];
        memcpy(text + length, piece->bytes, piece->length);
        length += piece->length;
    }
    text[length++] = '"';
    return length;
}

static void t_escapes_surrogates_and_broken_bytes_in_any_order(ctest_t *test) {
    static char text[SAME_BYTES * 2];
    uint32_t state = 7;
    for (uint32_t index = 0; index < SAME_MADE; index++) {
        size_t length = same_made(text, &state);
        size_t cut = 1 + same_drawn(&state, (uint32_t)length);
        CHECK(test, same_input_decodes(&(same_input){.bytes = text, .length = length, .max = SIZE_MAX}));
        CHECK(test, same_input_decodes(&(same_input){.bytes = text, .length = length, .max = same_drawn(&state, (uint32_t)length)}));
        CHECK(test, same_input_decodes(&(same_input){.bytes = text, .length = cut, .max = SIZE_MAX}));
    }
}

static void t_a_very_long_string_and_one_that_starts_later(ctest_t *test) {
    static char text[SAME_VERY_LONG + 2];
    same_plain(text, SAME_VERY_LONG);
    CHECK(test, same_at_each_limit((same_input){.bytes = text, .length = sizeof text}));
    memcpy(text + SAME_VERY_LONG / 2, "\\n", 2);
    CHECK(test, same_at_each_limit((same_input){.bytes = text, .length = sizeof text}));
    text[SAME_LONGEST] = '"';
    CHECK(test, same_at_each_limit((same_input){.bytes = text, .length = sizeof text, .start = SAME_LONGEST}));
}

CTEST_SUITE("jstr_same", {"every_length_with_and_without_its_end", t_every_length_with_and_without_its_end},
            {"every_byte_at_every_place", t_every_byte_at_every_place},
            {"a_start_at_the_end_or_past_it", t_a_start_at_the_end_or_past_it},
            {"escapes_surrogates_and_broken_bytes_in_any_order", t_escapes_surrogates_and_broken_bytes_in_any_order},
            {"a_very_long_string_and_one_that_starts_later", t_a_very_long_string_and_one_that_starts_later})
