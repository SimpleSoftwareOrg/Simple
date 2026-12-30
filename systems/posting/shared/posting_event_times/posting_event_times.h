#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_POSTING_EVENT_TIMES_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_POSTING_EVENT_TIMES_H

#include <stdbool.h>
#include <stdint.h>

enum {
    POSTING_EVENT_TIMES_ROWS = 512,
    POSTING_EVENT_TIMES_GONE = 1024,
    POSTING_EVENT_SEATS = 128,
    POSTING_EVENT_TIMES_ID_BYTES = 16,
    POSTING_EVENT_TIMES_KINDS = 6
};

typedef enum posting_event_fact_kind {
    POSTING_EVENT_CORE = 0,
    POSTING_EVENT_NAME = 1,
    POSTING_EVENT_SLUG = 2,
    POSTING_EVENT_CONTENT = 3,
    POSTING_EVENT_TICKETS = 4,
    POSTING_EVENT_IMAGES = 5,
    POSTING_EVENT_REMOVED = 6
} posting_event_fact_kind;

typedef enum posting_event_phase {
    POSTING_EVENT_UNKNOWN = 0,
    POSTING_EVENT_UPCOMING = 1,
    POSTING_EVENT_ENDED = 2
} posting_event_phase;

typedef struct posting_event_fact {
    const uint8_t *event_id;
    uint64_t source_seq;
    int64_t time_us;
    int64_t end_utc;
    posting_event_fact_kind kind;
} posting_event_fact;

typedef struct posting_event_row {
    uint8_t event_id[POSTING_EVENT_TIMES_ID_BYTES];
    uint64_t fact_seq[POSTING_EVENT_TIMES_KINDS];
    int64_t end_utc;
    uint64_t removed_seq;
    uint8_t held;
    uint8_t has_removed;
    uint8_t used;
    uint8_t reserved[5];
} posting_event_row;

typedef struct posting_event_gone {
    uint8_t event_id[POSTING_EVENT_TIMES_ID_BYTES];
    uint64_t last_seq;
} posting_event_gone;

typedef struct posting_event_times {
    posting_event_row rows[POSTING_EVENT_TIMES_ROWS];
    posting_event_gone gone[POSTING_EVENT_TIMES_GONE];
    int64_t newest_us;
    int64_t leap_us;
    uint64_t floor_seq;
    uint64_t highest_seq;
    uint32_t gone_count;
    uint32_t refused;
    uint8_t has_newest;
    uint8_t has_floor;
    uint8_t reserved[6];
} posting_event_times;

typedef struct posting_event_seat {
    const uint8_t *event_id;
    int64_t end_utc;
    uint64_t order;
    uint8_t has_core;
    uint8_t is_pinned;
    uint8_t reserved[6];
} posting_event_seat;

typedef posting_event_seat (*posting_event_seat_fn)(const void *state, uint32_t index);

typedef struct posting_event_seats {
    const void *state;
    posting_event_seat_fn seat_at;
    uint32_t count;
    uint8_t reserved[4];
} posting_event_seats;

__attribute__((warn_unused_result)) uint32_t posting_event_seats_free(const posting_event_times *times, const posting_event_seats *seats,
                                                                      const posting_event_fact *fact);

void posting_event_times_see(posting_event_times *times, int64_t time_us);
void posting_event_times_tick(posting_event_times *times, int64_t time_us);
__attribute__((warn_unused_result)) bool posting_event_times_is_late(const posting_event_times *times, int64_t time_us);
__attribute__((warn_unused_result)) int64_t posting_event_times_now(const posting_event_times *times);
__attribute__((warn_unused_result)) bool posting_event_times_is_news(const posting_event_times *times, const posting_event_fact *fact);
__attribute__((warn_unused_result)) bool posting_event_times_take(posting_event_times *times, const posting_event_fact *fact);
__attribute__((warn_unused_result)) bool posting_event_times_end(const posting_event_times *times, const uint8_t *event_id, int64_t *end_utc);
__attribute__((warn_unused_result)) posting_event_phase posting_event_times_phase(const posting_event_times *times, const uint8_t *event_id);
__attribute__((warn_unused_result)) bool posting_event_times_removed(const posting_event_times *times, const uint8_t *event_id);
__attribute__((warn_unused_result)) bool posting_event_times_holds(const posting_event_times *times, const uint8_t *event_id, posting_event_fact_kind kind);

#endif
