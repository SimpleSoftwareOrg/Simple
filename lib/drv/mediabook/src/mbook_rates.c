#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediabook/mediabook.h"

static bool within(const mbook_window *window, uint32_t most, uint32_t span_ms, uint64_t now_ms) {
    if (now_ms < window->began_ms || now_ms - window->began_ms >= span_ms) return true;
    return window->count < most;
}

static void count(mbook_window *window, uint32_t span_ms, uint64_t now_ms) {
    if (window->count == 0 || now_ms < window->began_ms || now_ms - window->began_ms >= span_ms) {
        *window = (mbook_window){.began_ms = now_ms, .count = 0};
    }
    if (window->count < UINT32_MAX) window->count++;
}

static uint32_t person_of(const mbook_rates *rates, const mbook_email *email) {
    for (uint32_t index = 0; index < MBOOK_PEOPLE; index++) {
        const mbook_email *held = &rates->rows[index].email;
        if (held->len == email->len && memcmp(held->text, email->text, email->len) == 0) return index;
    }
    return MBOOK_NONE;
}

static bool idle(const mbook_person *person, uint64_t now_ms) {
    if (person->email.len == 0) return true;
    return now_ms >= person->last_ms && now_ms - person->last_ms >= MBOOK_HOUR_MS;
}

static uint32_t idle_row(const mbook_rates *rates, uint64_t now_ms) {
    for (uint32_t index = 0; index < MBOOK_PEOPLE; index++) {
        if (idle(&rates->rows[index], now_ms)) return index;
    }
    return MBOOK_NONE;
}

bool mbook_allowed(const mbook_rates *rates, const mbook_email *email, mbook_act act, uint64_t now_ms) {
    uint32_t index = email->len == 0 ? MBOOK_NONE : person_of(rates, email);
    const mbook_person *person;
    if (email->len == 0) return false;
    if (index == MBOOK_NONE) return idle_row(rates, now_ms) != MBOOK_NONE;
    person = &rates->rows[index];
    if (act == MBOOK_ACT_OPEN) return within(&person->opens_hour, MBOOK_OPENS_HOUR, MBOOK_HOUR_MS, now_ms);
    if (!within(&person->misses, MBOOK_MISSES, MBOOK_MISSES_MS, now_ms)) return false;
    if (!within(&person->reads_minute, MBOOK_READS_MINUTE, MBOOK_MINUTE_MS, now_ms)) return false;
    return within(&person->reads_hour, MBOOK_READS_HOUR, MBOOK_HOUR_MS, now_ms);
}

static mbook_person *person_for(mbook_rates *rates, const mbook_email *email, uint64_t now_ms) {
    uint32_t index = person_of(rates, email);
    if (index != MBOOK_NONE) return &rates->rows[index];
    index = idle_row(rates, now_ms);
    if (index == MBOOK_NONE) return NULL;
    memset(&rates->rows[index], 0, sizeof rates->rows[index]);
    rates->rows[index].email = *email;
    return &rates->rows[index];
}

void mbook_note(mbook_rates *rates, const mbook_email *email, mbook_act act, uint64_t now_ms) {
    mbook_person *person = email->len == 0 ? NULL : person_for(rates, email, now_ms);
    if (person == NULL) return;
    person->last_ms = now_ms;
    if (act == MBOOK_ACT_MISS) count(&person->misses, MBOOK_MISSES_MS, now_ms);
    if (act == MBOOK_ACT_OPEN) count(&person->opens_hour, MBOOK_HOUR_MS, now_ms);
    if (act != MBOOK_ACT_READ) return;
    count(&person->reads_minute, MBOOK_MINUTE_MS, now_ms);
    count(&person->reads_hour, MBOOK_HOUR_MS, now_ms);
}
