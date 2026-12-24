#ifndef TOOLS_LAKE_PLACEREPLAY_SRC_PLACEREPLAY_INTERNAL_H
#define TOOLS_LAKE_PLACEREPLAY_SRC_PLACEREPLAY_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/placereplay/placereplay_play.h"

enum { PLACEREPLAY_MEAN = 0, PLACEREPLAY_STOPPED = 6, PLACEREPLAY_PUSHED_OUT = 12 };

demand placereplay_expect(void *context, const placesim_question *question);
void placereplay_ended(void *context, const placesim_end *end);
bool placereplay_write_decision(placereplay *work, const placesim_end *end);
bool placereplay_write_decision_head(placereplay *work);
bool placereplay_write_table(placereplay *work, const placereplay_out *out);

#endif
