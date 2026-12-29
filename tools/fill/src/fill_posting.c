#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "tools/fill/fill.h"

static uint32_t coming_events(const void *state) {
    const drafting_state *book = state;
    uint32_t coming = 0;
    for (uint32_t place = 0; place < DRAFTING_EVENTS_CAP; place++) {
        const drafting_event *event = &book->events[place];
        coming += event->has_core != 0 && event->core.end_utc >= book->last_now_utc ? 1u : 0u;
    }
    return coming;
}

static const fill_table tables[] = {
    {"posting", "posting.content", "channels", sizeof(posting_content_state), offsetof(posting_content_state, channels),
     sizeof(((const posting_content_state *)0)->channels[0]), sizeof(((const posting_content_state *)0)->channels), FILL_PLACES, NULL},
    {"posting", "posting.content", "posts_dropped", sizeof(posting_content_state), offsetof(posting_content_state, posts_dropped),
     sizeof(((const posting_content_state *)0)->posts_dropped), 0, FILL_LOST, NULL},
    {"posting", "posting.content", "pubs_dropped", sizeof(posting_content_state), offsetof(posting_content_state, pubs_dropped),
     sizeof(((const posting_content_state *)0)->pubs_dropped), 0, FILL_LOST, NULL},
    {"posting", "posting.content", "times.refused", sizeof(posting_content_state), offsetof(posting_content_state, times.refused),
     sizeof(((const posting_content_state *)0)->times.refused), 0, FILL_LOST, NULL},
    {.system = "posting", .state = "editorial.drafting", .table = "events.coming", .state_bytes = sizeof(drafting_state),
     .room = DRAFTING_EVENTS_CAP, .kind = FILL_COUNTED, .count = coming_events},
    {"posting", "channels.keys", "rows", sizeof(chan_keys_state), offsetof(chan_keys_state, rows),
     sizeof(((const chan_keys_state *)0)->rows[0]), sizeof(((const chan_keys_state *)0)->rows), FILL_PLACES, NULL},
};

const fill_list fill_posting = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
