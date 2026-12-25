#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/landshake/landshake.h"

enum { BEFORE_BIT = 1, TOUCHED_BIT = 2, SLOW_BIT = 4, FIGURES = 70, HEAD = 5, BITS = 8, REDS = 3 };
enum { FAST_MS = 10000, SLOW_MS = 10001, FAST_GREENS = 60, SLOW_GREENS = 20 };

typedef struct input {
    const uint8_t *data;
    size_t size;
} input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t byte_at(const input *bytes, size_t index) {
    return index < bytes->size ? bytes->data[index] : 0;
}

static bool has_bit(const input *bytes, uint8_t bit) {
    return (byte_at(bytes, 0) & bit) != 0;
}

static uint32_t figure_at(const input *bytes, size_t index) {
    return byte_at(bytes, index) % FIGURES;
}

static uint32_t greens_wanted(const input *bytes) {
    return has_bit(bytes, SLOW_BIT) ? SLOW_GREENS : FAST_GREENS;
}

static landshake_kind plain_ahead(landshake_counts ahead, uint32_t wanted) {
    uint32_t smaller = ahead.reds < ahead.greens ? ahead.reds : ahead.greens;
    landshake_kind kind = LANDSHAKE_RUN_AHEAD;
    if (ahead.greens >= wanted && ahead.reds == 0) kind = LANDSHAKE_NEW_HERE;
    if (ahead.reds >= REDS && ahead.greens == 0) kind = LANDSHAKE_RED_AHEAD;
    return smaller != 0 ? LANDSHAKE_OLD : kind;
}

static landshake_kind plain(const landshake_question *question, uint32_t wanted) {
    landshake_kind kind = plain_ahead(question->ahead, wanted);
    if (question->unsteady_before) kind = LANDSHAKE_OLD;
    if (!question->touched) kind = LANDSHAKE_OLD;
    if (question->change.reds == 0 || question->change.greens == 0) kind = LANDSHAKE_NO_QUESTION;
    return kind;
}

static bool same(landshake_counts left, landshake_counts right) {
    return left.reds == right.reds && left.greens == right.greens;
}

static void any_figures(const input *bytes) {
    landshake_question question = {.change = {figure_at(bytes, 1), figure_at(bytes, 2)},
                                   .ahead = {figure_at(bytes, 3), figure_at(bytes, 4)},
                                   .run_ms = has_bit(bytes, SLOW_BIT) ? SLOW_MS : FAST_MS,
                                   .unsteady_before = has_bit(bytes, BEFORE_BIT),
                                   .touched = has_bit(bytes, TOUCHED_BIT)};
    landshake_answer answer = landshake_next(&question);
    require(answer.kind == plain(&question, greens_wanted(bytes)));
    require(same(answer.change, question.change) && same(answer.ahead, question.ahead));
}

static bool is_red(const input *bytes, uint32_t run) {
    return (byte_at(bytes, HEAD + run / BITS) >> run % BITS & 1u) != 0;
}

static void check_end(landshake_answer answer, uint32_t wanted) {
    landshake_counts ahead = answer.ahead;
    if (answer.kind == LANDSHAKE_OLD) require(ahead.reds != 0 && ahead.greens != 0);
    else if (answer.kind == LANDSHAKE_RED_AHEAD) require(ahead.reds == REDS && ahead.greens == 0);
    else require(answer.kind == LANDSHAKE_NEW_HERE && ahead.greens == wanted && ahead.reds == 0);
}

static void whole_question(const input *bytes) {
    landshake_question question = {.change = {1, 1}, .run_ms = has_bit(bytes, SLOW_BIT) ? SLOW_MS : FAST_MS, .touched = true};
    landshake_answer answer = landshake_next(&question);
    uint32_t wanted = greens_wanted(bytes);
    for (uint32_t run = 0; answer.kind == LANDSHAKE_RUN_AHEAD; run++) {
        require(run < wanted);
        if (is_red(bytes, run)) question.ahead.reds++;
        else question.ahead.greens++;
        answer = landshake_next(&question);
    }
    check_end(answer, wanted);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    input bytes = {data, size};
    any_figures(&bytes);
    whole_question(&bytes);
    return 0;
}
