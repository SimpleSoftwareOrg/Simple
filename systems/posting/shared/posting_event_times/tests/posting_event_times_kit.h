#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_EVENT_TIMES_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_EVENT_TIMES_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_event_times/posting_event_times.h"

enum { TIMES_KIT_NOW_S = 1800000000 };

extern posting_event_times times_kit_state;

void times_kit_reset(void);
void times_kit_id(uint8_t out[16], uint32_t number);
bool times_kit_set(uint32_t number, int64_t time_us, int64_t end_utc);
bool times_kit_put(uint32_t number, posting_event_fact_kind kind, int64_t time_us);
bool times_kit_news(uint32_t number, posting_event_fact_kind kind, int64_t time_us);
bool times_kit_holds(uint32_t number, posting_event_fact_kind kind);
posting_event_phase times_kit_phase(uint32_t number);

#endif
