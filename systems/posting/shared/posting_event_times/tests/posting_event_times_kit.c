#include <string.h>

#include "systems/posting/shared/posting_event_times/tests/posting_event_times_kit.h"

posting_event_times times_kit_state;

void times_kit_reset(void) {
    memset(&times_kit_state, 0, sizeof times_kit_state);
}

void times_kit_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    memcpy(out + 12, &number, sizeof number);
}

static bool times_kit_take(uint32_t number, posting_event_fact fact) {
    uint8_t event_id[16];
    times_kit_id(event_id, number);
    fact.event_id = event_id;
    return posting_event_times_take(&times_kit_state, &fact);
}

bool times_kit_set(uint32_t number, int64_t time_us, int64_t end_utc) {
    return times_kit_take(number, (posting_event_fact){.time_us = time_us, .end_utc = end_utc, .kind = POSTING_EVENT_CORE});
}

bool times_kit_put(uint32_t number, posting_event_fact_kind kind, int64_t time_us) {
    return times_kit_take(number, (posting_event_fact){.time_us = time_us, .kind = kind});
}

bool times_kit_news(uint32_t number, posting_event_fact_kind kind, int64_t time_us) {
    uint8_t event_id[16];
    posting_event_fact fact = {.event_id = event_id, .time_us = time_us, .kind = kind};
    times_kit_id(event_id, number);
    return posting_event_times_is_news(&times_kit_state, &fact);
}

bool times_kit_holds(uint32_t number, posting_event_fact_kind kind) {
    uint8_t event_id[16];
    times_kit_id(event_id, number);
    return posting_event_times_holds(&times_kit_state, event_id, kind);
}

posting_event_phase times_kit_phase(uint32_t number) {
    uint8_t event_id[16];
    times_kit_id(event_id, number);
    return posting_event_times_phase(&times_kit_state, event_id);
}
