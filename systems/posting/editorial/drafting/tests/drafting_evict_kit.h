#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_EVICT_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_EVICT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/drafting/drafting.h"

enum { DRAFTING_EVICT_NOW_S = 1800000000 };

void drafting_evict_id(uint8_t out[16], uint32_t number);
__attribute__((warn_unused_result)) bool drafting_evict_holds(const drafting_state *state, uint32_t number);
__attribute__((warn_unused_result)) bool drafting_evict_put(drafting_state *state, uint32_t number, int64_t end_utc, int64_t time_us);
__attribute__((warn_unused_result)) bool drafting_evict_put_now(drafting_state *state, uint32_t number, int64_t end_utc);
__attribute__((warn_unused_result)) bool drafting_evict_name(drafting_state *state, uint32_t number, uint16_t text_bytes);
__attribute__((warn_unused_result)) bool drafting_evict_post(drafting_state *state, uint32_t event_number, uint8_t post_state);
__attribute__((warn_unused_result)) bool drafting_evict_fill(drafting_state *state, int64_t first_end_utc);

#endif
