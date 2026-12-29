#ifndef SYSTEMS_POSTING_SHARED_POST_NIGHTS_POST_NIGHTS_FOLD_H
#define SYSTEMS_POSTING_SHARED_POST_NIGHTS_POST_NIGHTS_FOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/post_nights/post_nights.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"

typedef struct post_nights_fact {
    const uint8_t *post_id;
    const uint8_t *event_ids;
    int64_t now_utc;
    uint8_t count;
    uint8_t reserved[7];
} post_nights_fact;

__attribute__((warn_unused_result)) bool post_nights_take(post_nights_book *book, const posting_event_times *times, const post_nights_fact *fact);
__attribute__((warn_unused_result)) bool post_nights_takes_from(const post_nights_book *book, const post_nights_fact *fact,
                                                                uint8_t post_id[POST_NIGHTS_ID_BYTES]);
void post_nights_note_end(post_nights_book *book, const posting_event_times *times, const uint8_t event_id[POST_NIGHTS_ID_BYTES]);

#endif
