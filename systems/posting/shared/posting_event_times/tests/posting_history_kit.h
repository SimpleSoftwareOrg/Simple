#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_HISTORY_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_HISTORY_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { HISTORY_KIT_EVENTS = 48, HISTORY_KIT_STAMP_BYTES = 8, HISTORY_KIT_PAYLOAD_BYTES = 1024 };

typedef struct history_kit_fact {
    ev_head head;
    _Alignas(8) unsigned char payload[HISTORY_KIT_PAYLOAD_BYTES];
} history_kit_fact;

void history_kit_start(uint64_t seed);
__attribute__((warn_unused_result)) const history_kit_fact *history_kit_next(void);
void history_kit_id(uint8_t out[16], uint32_t event);
__attribute__((warn_unused_result)) uint32_t history_kit_stamp(uint32_t event, posting_event_fact_kind kind);
__attribute__((warn_unused_result)) int64_t history_kit_start_utc(uint32_t stamp);
void history_kit_text(char out[HISTORY_KIT_STAMP_BYTES], uint32_t stamp);

#endif
