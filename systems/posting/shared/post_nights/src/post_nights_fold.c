#include "systems/posting/shared/post_nights/post_nights_fold.h"

#include <string.h>

_Static_assert((int)POST_NIGHTS_ID_BYTES == (int)POSTING_EVENT_TIMES_ID_BYTES, "the names hold calendar ids");

enum { POST_NIGHTS_END_UNKNOWN = 0 };

bool post_nights_take(post_nights_book *book, const posting_event_times *times, const post_nights_fact *fact) {
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES] = {{0}};
    int64_t end_utc[POST_NIGHTS_MOST] = {0};
    const post_nights_list list = {.event_ids = event_ids, .end_utc = end_utc, .post_id = fact->post_id, .count = fact->count};
    if (fact->count > POST_NIGHTS_MOST) return false;
    for (uint32_t index = 0; index < fact->count; index++) {
        memcpy(event_ids[index], fact->event_ids + (size_t)index * POST_NIGHTS_ID_BYTES, POST_NIGHTS_ID_BYTES);
        if (!posting_event_times_end(times, event_ids[index], &end_utc[index])) end_utc[index] = POST_NIGHTS_END_UNKNOWN;
    }
    return post_nights_set(book, &list, fact->now_utc);
}

bool post_nights_takes_from(const post_nights_book *book, const post_nights_fact *fact, uint8_t post_id[POST_NIGHTS_ID_BYTES]) {
    const post_nights_row *row = post_nights_gives_way(book, fact->post_id, fact->now_utc);
    if (fact->count == 0 || row == NULL) return false;
    memcpy(post_id, row->post_id, POST_NIGHTS_ID_BYTES);
    return true;
}

void post_nights_note_end(post_nights_book *book, const posting_event_times *times, const uint8_t event_id[POST_NIGHTS_ID_BYTES]) {
    int64_t end_utc = 0;
    if (posting_event_times_end(times, event_id, &end_utc)) post_nights_event_end(book, event_id, end_utc);
}
