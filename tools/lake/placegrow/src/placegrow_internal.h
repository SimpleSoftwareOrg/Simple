#ifndef TOOLS_LAKE_PLACEGROW_SRC_PLACEGROW_INTERNAL_H
#define TOOLS_LAKE_PLACEGROW_SRC_PLACEGROW_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/placegrow/placegrow.h"

static const uint64_t PLACEGROW_NO_ANSWER = UINT64_MAX;

typedef struct placegrow_sample {
    uint64_t figures[PLACEGROW_FIGURES];
} placegrow_sample;

uint32_t placegrow_load_at(uint32_t index);
void placegrow_keep_answers(const placereplay *replay, uint64_t *answers);
placegrow_sample placegrow_sample_of(const placereplay *replay, const placereplay_total *total, const uint64_t *today_answers);
void placegrow_sum_add(placegrow_sum *sum, const placegrow_sample *sample, uint32_t seeds);
void placegrow_sum_finish(const placegrow_sum *sum, uint32_t seeds, placegrow_row *row);
int64_t placegrow_gain_of(const placegrow_row *row);
bool placegrow_write_report(placegrow *work, const placereplay_input *base, const placegrow_choices *choices,
                            const placereplay_out *out);

#endif
