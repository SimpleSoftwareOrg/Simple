#ifndef TOOLS_LAKE_SESSIONPLAY_SRC_SESSIONPLAY_WAVE_H
#define TOOLS_LAKE_SESSIONPLAY_SRC_SESSIONPLAY_WAVE_H

#include <stdint.h>

#include "lib/sim/simrng/simrng.h"
#include "tools/lake/sessionplay/sessionplay.h"

typedef struct sessionplay_wave {
    const sessionplay_profiles *profiles;
    uint32_t level;
    uint64_t base_ms;
    simrng_t *rng;
} sessionplay_wave;

void sessionplay_wave_reset(sessionplay_work *work, const sessionplay_input *input);
void sessionplay_wave_build(sessionplay_work *work, const sessionplay_wave *wave);
void sessionplay_wave_arrange(sessionplay_work *work, uint32_t first, uint32_t count);

#endif
