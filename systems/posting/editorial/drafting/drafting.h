#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_DRAFTING_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_DRAFTING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    DRAFTING_EVENTS_CAP = 64,
    DRAFTING_POSTS_CAP = 2048,
    DRAFTING_PUBS_CAP = 4096,
    DRAFTING_ROUTES_CAP = EDITORIAL_ROUTES_MAX,
    DRAFTING_CHANNELS_CAP = EDITORIAL_CHANNELS_MAX,
    DRAFTING_TICK_BATCH_MAX = 16,
    DRAFTING_CHECK_BATCH_MAX = 4,
    DRAFTING_ACTION_BATCH_MAX = 64,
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
    DRAFTING_EVENT_BYTES = 23880,
    DRAFTING_ROUTE_BYTES = 16,
    DRAFTING_CHANNEL_BYTES = 40,
    DRAFTING_POST_BYTES = 88,
    DRAFTING_PUB_BYTES = 40,
    DRAFTING_STATE_BYTES = 1943768
};

typedef struct drafting_event {
    calendar_event_set core;
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t name_len;
    uint8_t slug_len;
    uint8_t has_core;
    uint8_t has_content;
    uint8_t has_tickets;
    uint8_t has_images;
    uint8_t tickets_count;
    uint8_t tickets_cut;
    uint8_t images_count;
    uint8_t images_cut;
    uint8_t used;
    uint8_t reserved[5];
    char name[CALENDAR_TEXT_MAX];
    char slug[CALENDAR_TEXT_MAX];
    char djs[CALENDAR_DJS_MAX];
    char description_en[CALENDAR_DESCRIPTION_EN_MAX];
    char description_bg[CALENDAR_DESCRIPTION_BG_MAX];
    char short_description_en[CALENDAR_SHORT_DESCRIPTION_EN_MAX];
    char short_description_bg[CALENDAR_SHORT_DESCRIPTION_BG_MAX];
    char dress_code[CALENDAR_DRESS_CODE_MAX];
    char dress_code_bg[CALENDAR_DRESS_CODE_BG_MAX];
    calendar_ticket_row tickets[CALENDAR_TICKETS_MAX];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
} drafting_event;

typedef struct drafting_route {
    uint32_t lead_s;
    uint16_t route_id;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind_mask;
    uint8_t enabled;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t flags;
    uint8_t used;
    uint8_t reserved[2];
} drafting_route;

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

typedef struct drafting_scratch {
    drafting_event merged;
    editorial_draft_wanted draft;
    drafting_event_order order[DRAFTING_EVENTS_CAP];
    char text[EDITORIAL_TEXT_MAX];
    char suffix[256];
    uint8_t image_order[CALENDAR_IMAGES_MAX];
} drafting_scratch;

_Static_assert(sizeof(drafting_event) == DRAFTING_EVENT_BYTES, "drafting_event is 23,880 bytes");
_Static_assert(sizeof(drafting_route) == DRAFTING_ROUTE_BYTES, "drafting_route is 16 bytes");
_Static_assert(sizeof(drafting_channel) == DRAFTING_CHANNEL_BYTES, "drafting_channel is 40 bytes");
_Static_assert(sizeof(drafting_post) == DRAFTING_POST_BYTES, "drafting_post is 88 bytes");
_Static_assert(sizeof(drafting_pub) == DRAFTING_PUB_BYTES, "drafting_pub is 40 bytes");
_Static_assert(sizeof(drafting_state) == DRAFTING_STATE_BYTES, "drafting_state is 1,943,752 bytes");
_Static_assert(DRAFTING_STATE_BYTES <= EV_MAX_STATE_BYTES, "drafting_state fits EV_MAX_STATE_BYTES");
_Static_assert(sizeof(drafting_scratch) == 34624, "drafting_scratch is 34,624 bytes");

extern const ev_module drafting_module;

void drafting_init(drafting_state *state);
bool drafting_post_id(const uint8_t event_id[CALENDAR_ID_BYTES], uint8_t channel,
                      const char lang[EDITORIAL_LANG_BYTES], uint8_t out[EDITORIAL_ID_BYTES]);
uint16_t drafting_event_cut_mask(const drafting_event *event);
uint16_t drafting_cut_mask_for_lang(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES]);
bool drafting_has_field_lengths(const drafting_event *event);
uint16_t drafting_used_fields(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                              uint8_t image_count);
uint8_t drafting_select_images(const drafting_event *event, char out[EDITORIAL_IMAGES_BYTES],
                               uint8_t ordered[CALENDAR_IMAGES_MAX]);
bool drafting_source_hash(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                          uint8_t out[EDITORIAL_HASH_BYTES]);
uint16_t drafting_assemble_text(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                                char out[EDITORIAL_TEXT_MAX], char suffix[256]);
bool drafting_fold(drafting_state *state, const ev_head *head, const void *payload);

uint16_t drafting_window_days(const drafting_state *state);
size_t drafting_routes(const drafting_state *state, drafting_route *out, size_t cap);
size_t drafting_channels(const drafting_state *state, drafting_channel *out, size_t cap);
size_t drafting_event_channels(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES],
                               uint8_t *out, size_t cap);
uint32_t drafting_waiting_count(const drafting_state *state);
uint32_t drafting_live_changed_count(const drafting_state *state);
uint32_t drafting_attention_count(const drafting_state *state);
uint32_t drafting_unapplied_count(const drafting_state *state);
const drafting_event *drafting_event_find(const drafting_state *state,
                                          const uint8_t event_id[CALENDAR_ID_BYTES]);
const drafting_post *drafting_post_find(const drafting_state *state,
                                        const uint8_t post_id[EDITORIAL_ID_BYTES]);
const drafting_pub *drafting_pub_find(const drafting_state *state,
                                      const uint8_t pub_id[EDITORIAL_ID_BYTES]);

#endif
