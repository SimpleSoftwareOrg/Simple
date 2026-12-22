#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_SRC_POSTING_EVENT_TIMES_INTERNAL_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_SRC_POSTING_EVENT_TIMES_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_event_times/posting_event_times.h"

enum { POSTING_EVENT_TIMES_NONE = 65535 };

uint32_t posting_event_times_find_row(const posting_event_times *times, const uint8_t *event_id);
uint32_t posting_event_times_find_gone(const posting_event_times *times, const uint8_t *event_id);
posting_event_phase posting_event_times_row_phase(const posting_event_times *times, const posting_event_row *row);
bool posting_event_times_fact_ends(const posting_event_times *times, const posting_event_fact *fact);
posting_event_row *posting_event_times_claim(posting_event_times *times, const posting_event_fact *fact);

#endif
