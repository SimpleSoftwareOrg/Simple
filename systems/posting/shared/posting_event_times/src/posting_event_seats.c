#include <string.h>

#include "systems/posting/shared/posting_event_times/src/posting_event_times_internal.h"

static bool seat_ended_before(const posting_event_seat *left, const posting_event_seat *right) {
    if (left->has_core != right->has_core) return left->has_core == 0;
    if (left->has_core != 0 && left->end_utc != right->end_utc) return left->end_utc < right->end_utc;
    return memcmp(left->event_id, right->event_id, POSTING_EVENT_TIMES_ID_BYTES) < 0;
}

static uint32_t earliest_ended_seat(const posting_event_seats *seats, int64_t now_utc, bool pinned, bool with_coreless) {
    uint32_t best = seats->count;
    posting_event_seat first = {.event_id = NULL};
    for (uint32_t index = 0; index < seats->count; index++) {
        posting_event_seat seat = seats->seat_at(seats->state, index);
        if (seat.has_core != 0 ? seat.end_utc >= now_utc : !with_coreless) continue;
        if ((seat.is_pinned != 0) != pinned) continue;
        if (best != seats->count && !seat_ended_before(&seat, &first)) continue;
        best = index;
        first = seat;
    }
    return best;
}

static uint32_t farthest_seat(const posting_event_seats *seats, int64_t end_utc) {
    uint32_t best = seats->count;
    int64_t farthest = end_utc;
    for (uint32_t index = 0; index < seats->count; index++) {
        posting_event_seat seat = seats->seat_at(seats->state, index);
        if (seat.is_pinned != 0 || seat.has_core == 0 || seat.end_utc <= farthest) continue;
        best = index;
        farthest = seat.end_utc;
    }
    return best;
}

static int64_t fact_end(const posting_event_times *times, const posting_event_fact *fact) {
    int64_t end_utc = fact->end_utc;
    if (fact->kind != POSTING_EVENT_CORE && posting_event_times_end(times, fact->event_id, &end_utc)) return end_utc;
    return fact->end_utc;
}

uint32_t posting_event_seats_free(const posting_event_times *times, const posting_event_seats *seats, const posting_event_fact *fact) {
    posting_event_phase phase = posting_event_times_phase(times, fact->event_id);
    int64_t now_utc = posting_event_times_now(times);
    bool late = posting_event_times_is_late(times, fact->time_us);
    uint32_t index;
    if (phase == POSTING_EVENT_ENDED && fact->kind != POSTING_EVENT_CORE) return seats->count;
    index = earliest_ended_seat(seats, now_utc, false, !late);
    if (index == seats->count) index = earliest_ended_seat(seats, now_utc, true, !late);
    if (index != seats->count) {
        posting_event_seat seat = seats->seat_at(seats->state, index);
        return phase == POSTING_EVENT_ENDED && seat.has_core != 0 && seat.end_utc > fact->end_utc ? seats->count : index;
    }
    if (phase != POSTING_EVENT_UPCOMING) return seats->count;
    return late ? earliest_ended_seat(seats, now_utc, false, true) : farthest_seat(seats, fact_end(times, fact));
}
