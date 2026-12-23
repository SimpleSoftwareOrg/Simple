#include <string.h>

#include "systems/posting/shared/posting_event_times/tests/posting_dates_kit.h"

enum { DATES_KIT_EVERY = 24, DATES_KIT_STEP_S = 18 * 3600, DATES_KIT_LEAD_S = 80 * 86400 };

static uint32_t dates_kit_facts[DATES_KIT_FACTS];

bool dates_kit_is_upcoming(uint32_t number) {
    return number % DATES_KIT_EVERY == 0;
}

static int64_t dates_kit_told(uint32_t number) {
    return (int64_t)DATES_KIT_NOW_S - 86400 - (int64_t)(DATES_KIT_EVENTS - number) * DATES_KIT_STEP_S;
}

int64_t dates_kit_end(uint32_t number) {
    int64_t end_utc = dates_kit_told(number) + DATES_KIT_LEAD_S;
    int64_t latest = (int64_t)DATES_KIT_NOW_S - DATES_KIT_EVENTS + number - 1;
    if (dates_kit_is_upcoming(number)) return DATES_KIT_NOW_S + (int64_t)number * 3600;
    return end_utc < latest ? end_utc : latest;
}

static void dates_kit_swap(uint32_t left, uint32_t right) {
    uint32_t kept = dates_kit_facts[left];
    dates_kit_facts[left] = dates_kit_facts[right];
    dates_kit_facts[right] = kept;
}

void dates_kit_start(dates_kit_order order, uint32_t seed) {
    uint64_t mixed = seed;
    uint32_t width = order == DATES_KIT_ANY_EVENT ? 2 : 1;
    for (uint32_t fact = 0; fact < DATES_KIT_FACTS; fact++) dates_kit_facts[fact] = fact;
    if (order == DATES_KIT_LOG) return;
    for (uint32_t left = DATES_KIT_FACTS / width - 1; left > 0; left--) {
        uint32_t right = 0;
        uint64_t picked;
        mixed = mixed * 6364136223846793005u + 1442695040888963407u;
        picked = (mixed >> 33u) % (left + 1);
        memcpy(&right, &picked, sizeof right);
        for (uint32_t part = 0; part < width; part++) dates_kit_swap(left * width + part, right * width + part);
    }
}

dates_kit_fact dates_kit_at(uint32_t index) {
    uint32_t number = dates_kit_facts[index] / 2 + 1;
    dates_kit_fact fact = {.told_utc = dates_kit_told(number), .end_utc = dates_kit_end(number), .number = number};
    fact.source_seq = (uint64_t)dates_kit_facts[index] + 1u;
    fact.is_set = dates_kit_facts[index] % 2 == 0;
    return fact;
}
