#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textpool/tests/textpool_model.h"

enum { STEPS = 20000, CHOICES = 6, SHAPES = 6, SHIFT_FIRST = 13, SHIFT_SECOND = 7, SHIFT_THIRD = 17, TEXT_SHIFT = 8, ENOUGH = 50 };

typedef struct shape {
    uint32_t bytes;
    uint32_t rows;
} shape;

static const shape shapes[SHAPES] = {{255, 12}, {200, 12}, {120, 12}, {90, 5}, {255, 4}, {255, 1}};
static const model_action choices[CHOICES] = {MODEL_PUT, MODEL_USE, MODEL_DROP, MODEL_DROP, MODEL_DROP, MODEL_WRONG};
static model g_model;
static uint64_t g_seed;

static uint64_t next_number(void) {
    g_seed ^= g_seed << SHIFT_FIRST;
    g_seed ^= g_seed >> SHIFT_SECOND;
    g_seed ^= g_seed << SHIFT_THIRD;
    return g_seed;
}

static void t_a_used_text_is_never_overwritten(ctest_t *test) {
    g_seed = 1121;
    for (uint32_t index = 0; index < SHAPES; index++) {
        uint32_t good = 0;
        model_begin(&g_model, shapes[index].bytes, shapes[index].rows);
        while (good < STEPS) {
            uint64_t number = next_number();
            if (!model_step(&g_model, choices[number % CHOICES], number >> TEXT_SHIFT & UINT8_MAX)) break;
            good++;
        }
        CHECK_EQ_U64(test, good, STEPS);
        CHECK(test, g_model.gone > ENOUGH);
        CHECK(test, g_model.fulls > ENOUGH);
        CHECK(test, g_model.moves > ENOUGH || shapes[index].rows == 1);
    }
}

CTEST_SUITE("textpool_model", {"a_used_text_is_never_overwritten", t_a_used_text_is_never_overwritten})
