#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"

enum { POSTS_MICROS_PER_SECOND = 1000000 };

typedef enum posts_row_use {
    POSTS_ROW_WITHOUT_POSTS = 0,
    POSTS_ROW_FINISHED = 1,
    POSTS_ROW_HELD = 2
} posts_row_use;

int64_t posts_fold_time_utc(const ev_head *head) {
    int64_t seconds = head->time_us / POSTS_MICROS_PER_SECOND;
    return head->time_us % POSTS_MICROS_PER_SECOND < 0 ? seconds - 1 : seconds;
}

static bool posts_entry_is_finished(const posts_entry *entry, int64_t now_utc) {
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return true;
    return entry->event_start_utc < now_utc;
}

static posts_row_use posts_row_use_of(const posts_state *state, size_t row, int64_t now_utc) {
    posts_row_use use = POSTS_ROW_WITHOUT_POSTS;
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &state->entries[idx];
        if (entry->state == 0) continue;
        if (memcmp(entry->event_id, state->events[row].event_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!posts_entry_is_finished(entry, now_utc)) return POSTS_ROW_HELD;
        use = POSTS_ROW_FINISHED;
    }
    return use;
}

static bool posts_row_is_older(const posts_state *state, size_t row, size_t best) {
    return best >= POSTS_EVENTS_CAP || state->events[row].order < state->events[best].order;
}

size_t posts_find_evictable_row(const posts_state *state, int64_t now_utc) {
    size_t finished = POSTS_EVENTS_CAP;
    size_t without_posts = POSTS_EVENTS_CAP;
    for (size_t row = 0; row < POSTS_EVENTS_CAP; row++) {
        posts_row_use use = posts_row_use_of(state, row, now_utc);
        if (use == POSTS_ROW_FINISHED && posts_row_is_older(state, row, finished)) finished = row;
        if (use == POSTS_ROW_WITHOUT_POSTS && posts_row_is_older(state, row, without_posts)) without_posts = row;
    }
    return finished < POSTS_EVENTS_CAP ? finished : without_posts;
}
