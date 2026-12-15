#include "systems/outside/icash/icash_running/icash_running.h"

enum { CALENDAR_PUBLISHED = 1, CALENDAR_COMPLETED = 2 };

static bool listed(const calendar_event_set *core) {
    if (core->brand == 0) return false;
    return core->status == CALENDAR_PUBLISHED || core->status == CALENDAR_COMPLETED;
}

static bool started(const calendar_event_set *core, int64_t now_utc) {
    if (core->start_utc < INT64_MIN + ICASH_RUNNING_LEAD_S) return true;
    return now_utc >= core->start_utc - ICASH_RUNNING_LEAD_S;
}

static bool not_over(const calendar_event_set *core, int64_t now_utc) {
    if (core->end_utc > INT64_MAX - ICASH_RUNNING_TAIL_S) return true;
    return now_utc < core->end_utc + ICASH_RUNNING_TAIL_S;
}

static bool opens_later(const calendar_event_set *core, int64_t now_utc) {
    if (!listed(core) || core->start_utc <= INT64_MIN + ICASH_RUNNING_LEAD_S) return false;
    return core->start_utc - ICASH_RUNNING_LEAD_S > now_utc;
}

bool icash_running_open(const outside_venue_venue *venue, int64_t now_utc) {
    const outside_venue_event *found[ICASH_RUNNING_SCAN];
    outside_venue_span span = {.from_utc = now_utc, .to_utc = now_utc};
    size_t count;
    if (venue == NULL || now_utc == INT64_MAX) return false;
    span.to_utc = now_utc + 1;
    count = outside_venue_events_between(venue, &span, found, ICASH_RUNNING_SCAN);
    for (size_t index = 0; index < count; index++) {
        const calendar_event_set *core = &found[index]->core;
        if (listed(core) && started(core, now_utc) && not_over(core, now_utc)) return true;
    }
    return false;
}

int64_t icash_running_next_open(const outside_venue_venue *venue, int64_t now_utc, uint32_t horizon_s) {
    const outside_venue_event *found[ICASH_RUNNING_SCAN];
    outside_venue_span span = {.from_utc = now_utc, .to_utc = now_utc};
    int64_t first = INT64_MAX;
    int64_t reach = horizon_s;
    size_t count;
    if (venue == NULL || now_utc >= INT64_MAX - ICASH_RUNNING_LEAD_S - reach - 1) return first;
    span.to_utc = now_utc + ICASH_RUNNING_LEAD_S + reach + 1;
    count = outside_venue_events_between(venue, &span, found, ICASH_RUNNING_SCAN);
    for (size_t index = 0; index < count && index < ICASH_RUNNING_SCAN; index++) {
        const calendar_event_set *core = &found[index]->core;
        if (opens_later(core, now_utc) && core->start_utc - ICASH_RUNNING_LEAD_S < first) {
            first = core->start_utc - ICASH_RUNNING_LEAD_S;
        }
    }
    return first;
}
