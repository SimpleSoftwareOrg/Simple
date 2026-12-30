#ifndef LIB_DS_LANDBLAME_TESTS_LANDBLAME_KIT_H
#define LIB_DS_LANDBLAME_TESTS_LANDBLAME_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landblame/landblame.h"
#include "lib/sim/simrng/simrng.h"

enum { KIT_ALWAYS = 100, KIT_RUNS = 64 };

typedef struct kit_world {
    uint32_t count;
    uint32_t machines;
    uint32_t needed_reds;
    uint8_t step_red[LANDBLAME_STEPS];
    uint8_t alone_red[LANDBLAME_STEPS];
} kit_world;

typedef struct kit_result {
    landblame_answer answer;
    char runs_asked[KIT_RUNS * 2 + 1];
    uint32_t runs;
    uint32_t trees;
} kit_result;

__attribute__((warn_unused_result)) kit_result landblame_kit_ask(const kit_world *world, simrng_t *random);

#endif
