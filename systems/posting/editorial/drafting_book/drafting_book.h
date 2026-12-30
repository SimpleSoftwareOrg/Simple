#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_BOOK_DRAFTING_BOOK_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_BOOK_DRAFTING_BOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_route/posting_route.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    DRAFTING_EVENTS_CAP = POSTING_EVENT_SEATS,
    DRAFTING_POSTS_CAP = 2048,
    DRAFTING_PUBS_CAP = 4096,
    DRAFTING_ROUTES_CAP = EDITORIAL_ROUTES_MAX,
    DRAFTING_CHANNELS_CAP = EDITORIAL_CHANNELS_MAX,
    DRAFTING_WINDOW_MIN_DAYS = EDITORIAL_PLANNING_WINDOW_MIN_DAYS,
    DRAFTING_WINDOW_DEFAULT_DAYS = EDITORIAL_PLANNING_WINDOW_DEFAULT_DAYS,
    DRAFTING_WINDOW_MAX_DAYS = EDITORIAL_PLANNING_WINDOW_MAX_DAYS,
    DRAFTING_SECONDS_PER_DAY = 86400
};

enum {
    DRAFTING_STATUS_DRAFT = 0,
    DRAFTING_STATUS_PUBLISHED = 1,
    DRAFTING_STATUS_COMPLETED = 2,
    DRAFTING_STATUS_CANCELLED = 3,
    DRAFTING_STATUS_HIDDEN = 4
};

enum {
    DRAFTING_ROUTE_BYTES = 16,
    DRAFTING_CHANNEL_BYTES = 40,
    DRAFTING_POST_BYTES = 88,
    DRAFTING_PUB_BYTES = 40,
    DRAFTING_STATE_BYTES = 3472088
};

enum { DRAFTING_TOUCH_EDITED = 1, DRAFTING_TOUCH_APPROVED = 2 };

enum { DRAFTING_MARK_ZONE = 1, DRAFTING_MARK_OFF = 2 };

enum { DRAFTING_PUB_TOLD = 31, DRAFTING_PUB_OVERTAKEN = 128 };

typedef posting_route_row drafting_route;

typedef struct drafting_channel {
    uint8_t channel;
    uint8_t mode;
    uint8_t enabled;
    uint8_t lang_count;
    uint8_t name_bytes;
    uint8_t used;
    uint8_t reserved[2];
    char name[EDITORIAL_CHANNEL_NAME_MAX];
} drafting_channel;

typedef struct drafting_post {
    uint64_t made_seq;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t source_hash[EDITORIAL_HASH_BYTES];
    uint32_t revision;
    uint8_t state;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t used;
    uint8_t event_known;
    uint8_t touched;
    uint8_t changed;
    uint8_t marked;
    uint8_t reserved;
} drafting_post;

typedef struct drafting_pub {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
    uint8_t attention_mask;
    uint8_t used;
} drafting_pub;

typedef struct drafting_state {
    drafting_event events[DRAFTING_EVENTS_CAP];
    drafting_post posts[DRAFTING_POSTS_CAP];
    drafting_pub pubs[DRAFTING_PUBS_CAP];
    drafting_route routes[DRAFTING_ROUTES_CAP];
    drafting_channel channels[DRAFTING_CHANNELS_CAP];
    posting_event_times times;
    int64_t last_now_utc;
    uint32_t event_count;
    uint32_t post_count;
    uint32_t pub_count;
    uint32_t route_count;
    uint32_t unapplied;
    uint32_t wake_s;
    uint16_t window_days;
    uint8_t has_now;
    uint8_t reserved[5];
} drafting_state;

typedef struct drafting_event_order {
    int64_t start_utc;
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t slot;
    uint8_t reserved[6];
} drafting_event_order;

_Static_assert(sizeof(drafting_route) == DRAFTING_ROUTE_BYTES, "drafting_route is 16 bytes");
_Static_assert(sizeof(drafting_channel) == DRAFTING_CHANNEL_BYTES, "drafting_channel is 40 bytes");
_Static_assert(sizeof(drafting_post) == DRAFTING_POST_BYTES, "drafting_post is 88 bytes");
_Static_assert(sizeof(drafting_pub) == DRAFTING_PUB_BYTES, "drafting_pub is 40 bytes");
_Static_assert(sizeof(drafting_state) == DRAFTING_STATE_BYTES, "drafting_state is 3,472,088 bytes");
_Static_assert(DRAFTING_STATE_BYTES <= EV_MAX_STATE_BYTES, "drafting_state fits EV_MAX_STATE_BYTES");

void drafting_init(drafting_state *state);
__attribute__((warn_unused_result)) bool drafting_post_id(const uint8_t event_id[CALENDAR_ID_BYTES], uint8_t channel,
                                                          const char lang[EDITORIAL_LANG_BYTES], uint8_t out[EDITORIAL_ID_BYTES]);

__attribute__((warn_unused_result)) bool drafting_route_matches(const drafting_state *state, const drafting_route *route, const drafting_event *event);
__attribute__((warn_unused_result)) uint16_t drafting_window_days(const drafting_state *state);
__attribute__((warn_unused_result)) size_t drafting_routes(const drafting_state *state, drafting_route *out, size_t cap);
__attribute__((warn_unused_result)) size_t drafting_channels(const drafting_state *state, drafting_channel *out, size_t cap);
__attribute__((warn_unused_result)) size_t drafting_event_channels(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES],
                                                                   uint8_t *out, size_t cap);
__attribute__((warn_unused_result)) uint32_t drafting_waiting_count(const drafting_state *state);
__attribute__((warn_unused_result)) uint32_t drafting_live_changed_count(const drafting_state *state, const posting_content_state *content);
__attribute__((warn_unused_result)) uint32_t drafting_attention_count(const drafting_state *state);
__attribute__((warn_unused_result)) uint32_t drafting_unapplied_count(const drafting_state *state);
__attribute__((warn_unused_result)) const drafting_event *drafting_event_find(const drafting_state *state,
                                                                              const uint8_t event_id[CALENDAR_ID_BYTES]);
__attribute__((warn_unused_result)) const drafting_post *drafting_post_find(const drafting_state *state,
                                                                            const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const drafting_pub *drafting_pub_find(const drafting_state *state,
                                                                          const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) core_str_t drafting_channel_name(const drafting_state *drafting, uint8_t channel);
__attribute__((warn_unused_result)) core_str_t drafting_event_title(const drafting_state *drafting, const uint8_t event_id[CALENDAR_ID_BYTES]);

#endif
