#include "systems/posting/shared/post_names/post_names_fold.h"

#include <string.h>

_Static_assert((int)POST_NAMES_ID_BYTES == (int)POSTING_EVENT_TIMES_ID_BYTES, "the names hold calendar ids");

bool post_names_take(post_names_book *book, const posting_event_times *times, const post_names_fact *fact) {
    uint8_t event_ids[POST_NAMES_MOST][POST_NAMES_ID_BYTES] = {{0}};
    int64_t end_utc[POST_NAMES_MOST] = {0};
    const post_names_list list = {.event_ids = event_ids, .end_utc = end_utc, .post_id = fact->post_id, .count = fact->count};
    if (fact->count > POST_NAMES_MOST) return false;
    for (uint32_t index = 0; index < fact->count; index++) {
        memcpy(event_ids[index], fact->event_ids + (size_t)index * POST_NAMES_ID_BYTES, POST_NAMES_ID_BYTES);
        (void)posting_event_times_end(times, event_ids[index], &end_utc[index]);
    }
    return post_names_set(book, &list, fact->now_utc);
}

void post_names_note_end(post_names_book *book, const posting_event_times *times, const uint8_t event_id[POST_NAMES_ID_BYTES]) {
    int64_t end_utc = 0;
    if (posting_event_times_end(times, event_id, &end_utc)) post_names_event_end(book, event_id, end_utc);
}
