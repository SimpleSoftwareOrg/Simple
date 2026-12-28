#ifndef SYSTEMS_POSTING_SHARED_POST_NAMES_POST_NAMES_FOLD_H
#define SYSTEMS_POSTING_SHARED_POST_NAMES_POST_NAMES_FOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/post_names/post_names.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"

typedef struct post_names_fact {
    const uint8_t *post_id;
    const uint8_t *event_ids;
    int64_t now_utc;
    uint8_t count;
    uint8_t reserved[7];
} post_names_fact;

bool post_names_take(post_names_book *book, const posting_event_times *times, const post_names_fact *fact);
void post_names_note_end(post_names_book *book, const posting_event_times *times, const uint8_t event_id[POST_NAMES_ID_BYTES]);

#endif
