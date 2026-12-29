#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_POSTING_CONTENT_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_POSTING_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/post_nights/post_nights.h"
#include "systems/posting/shared/post_week/post_week.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_approval/posting_button.h"
#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_book/posting_book_verdict.h"
#include "systems/posting/shared/posting_event_book/posting_event_book.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_last_look/posting_last_look.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"
#include "systems/posting/shared/posting_roles/posting_roles.h"
#include "systems/posting/shared/posting_route/posting_route.h"
#include "systems/posting/shared/posting_send_check/posting_send_check.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    POSTING_CONTENT_POSTS_CAP = POSTING_BOOK_POSTS,
    POSTING_CONTENT_PUBS_CAP = POSTING_BOOK_PUBS,
    POSTING_CONTENT_EVENTS_CAP = POSTING_EVENT_BOOK_ROWS,
    POSTING_CONTENT_ROUTES_CAP = EDITORIAL_ROUTES_MAX,
    POSTING_CONTENT_CHANNELS_CAP = EDITORIAL_CHANNELS_MAX,
    POSTING_CONTENT_IMAGES_MAX = EDITORIAL_IMAGES_MAX,
    POSTING_CONTENT_ROUTE_IDS_MAX = EDITORIAL_ROUTE_IDS_MAX,
    POSTING_CONTENT_LIVE_KEPT = POSTING_BOOK_LIVE_KEPT,
    POSTING_CONTENT_LIVE_LEAVING = POSTING_BOOK_LIVE_LEAVING,
    POSTING_CONTENT_ROUTE_ID_BYTES = EDITORIAL_ROUTE_ID_BYTES_MAX,
    POSTING_CONTENT_IMAGE_BASE_MAX = EDITORIAL_IMAGE_BASE_MAX,
    POSTING_CONTENT_SLUG_BYTES = POSTING_BUTTON_SLUG_MAX,
    POSTING_CONTENT_BUTTON_BYTES = POSTING_BUTTON_ADDRESS_MAX
};

enum { POSTING_CONTENT_NOT_HELD = 0, POSTING_CONTENT_HELD_UNKNOWN = 255 };

typedef posting_route_ids posting_content_route_ids;

typedef struct posting_content_channel {
    editorial_channel_desc desc;
    uint8_t has_desc;
    uint8_t has_set;
    uint8_t mode;
    uint8_t enabled;
    uint8_t mode_said;
    uint8_t reserved[3];
} posting_content_channel;

typedef posting_book_post posting_content_post;
typedef posting_book_pub posting_content_pub;

typedef posting_event_book_event posting_content_event;

typedef struct posting_content_state {
    posting_content_post posts[POSTING_CONTENT_POSTS_CAP];
    posting_content_pub pubs[POSTING_CONTENT_PUBS_CAP];
    posting_content_event events[POSTING_CONTENT_EVENTS_CAP];
    posting_content_channel channels[POSTING_CONTENT_CHANNELS_CAP];
    posting_route_table places;
    editorial_rule_zone_set zone;
    uint64_t next_order;
    uint32_t posts_dropped;
    uint32_t pubs_dropped;
    uint32_t events_dropped;
    uint32_t unapplied;
    uint16_t image_base_bytes;
    uint8_t has_image_base;
    uint8_t has_zone;
    uint8_t reserved[4];
    posting_route_counts changes;
    char image_base[POSTING_CONTENT_IMAGE_BASE_MAX];
    posting_roles_row roles[POSTING_ROLES_CAP];
    posting_event_times times;
    posting_pictures_book pictures;
    posting_last_look_book last_look;
    post_nights_book names;
} posting_content_state;

typedef struct posting_content_call {
    const uint8_t *pub_id;
    int64_t time_us;
    uint16_t operation;
    uint8_t reserved[6];
} posting_content_call;

typedef struct posting_content_image {
    uint8_t variant_len;
    uint8_t has_url;
    uint16_t url_len;
    uint8_t reserved[4];
    char variant[CALENDAR_IMAGE_VARIANT_MAX];
    char url[CALENDAR_IMAGE_URL_MAX];
} posting_content_image;

typedef struct posting_content_view {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint32_t revision;
    uint8_t channel;
    uint8_t mode;
    uint8_t pub_state;
    uint8_t approved;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t has_desc;
    uint8_t has_image_base;
    uint8_t image_count;
    uint8_t has_remote_id;
    uint8_t has_event;
    uint8_t has_event_time;
    uint8_t has_offsets;
    uint8_t story;
    uint8_t approved_edit;
    uint8_t pictures_why;
    uint8_t live_picture;
    uint8_t starts_past;
    core_str_t text;
    core_str_t remote_id;
    core_str_t event_title;
    core_str_t event_slug;
    int64_t event_start_utc;
    int64_t event_end_utc;
    int32_t start_offset_s;
    int32_t end_offset_s;
    int64_t sent_start_utc;
    int32_t sent_offset_s;
    editorial_channel_desc desc;
    posting_content_image images[POSTING_CONTENT_IMAGES_MAX];
    posting_content_route_ids route_ids;
    uint8_t place_moved;
    uint8_t message_moved;
    uint8_t account;
    uint8_t reserved[5];
} posting_content_view;

typedef struct posting_content_counts {
    uint32_t posts_used;
    uint32_t pubs_used;
    uint32_t pubs_final;
    uint32_t events_used;
    uint32_t posts_dropped;
    uint32_t pubs_dropped;
    uint32_t events_dropped;
    uint32_t unapplied;
} posting_content_counts;

_Static_assert(sizeof(posting_content_state) <= EV_MAX_STATE_BYTES, "posting_content_state fits EV_MAX_STATE_BYTES");

_Static_assert(POSTING_CONTENT_CHANNELS_CAP <= POSTING_LAST_LOOK_CHANNELS, "every channel has its last look");

extern const ev_module posting_content_module;

__attribute__((warn_unused_result)) bool posting_content_lookup(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                posting_content_view *out);
__attribute__((warn_unused_result)) bool posting_content_by_hand(const posting_content_state *state, uint8_t channel);
__attribute__((warn_unused_result)) posting_stay posting_content_stays(const posting_content_state *state, const posting_content_call *call);
__attribute__((warn_unused_result)) bool posting_content_lookup_to_call(const posting_content_state *state, const posting_content_call *call,
                                                                        posting_content_view *out);
__attribute__((warn_unused_result)) bool posting_content_post_hash(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                   uint32_t revision, uint8_t out_hash[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_glance(const posting_content_state *state, const posting_content_post *post,
                                                                posting_content_approval *dest);
__attribute__((warn_unused_result)) bool posting_content_approval_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                     posting_content_approval *out);
__attribute__((warn_unused_result)) const posting_route_ids *posting_content_sent_place(const posting_content_state *state,
                                                                                        const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_is_beside_live(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t posting_content_held_why(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_waits_only_for(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_place_held(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_book_answer posting_content_out_of_post(const posting_content_state *state,
                                                                                    const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_book_answer posting_content_out_of_any(const posting_content_state *state,
                                                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_book_answer posting_content_out_of_pub(const posting_content_state *state,
                                                                                   const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_is_held(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_is_looked_for(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const uint8_t *posting_content_unclear_pub(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                               uint32_t revision);
__attribute__((warn_unused_result)) const uint8_t *posting_content_without_number(const posting_content_state *state,
                                                                                  const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) core_str_t posting_content_find_route_id(const posting_content_view *view, uint8_t kind);
__attribute__((warn_unused_result)) bool posting_content_channel_of(const posting_content_state *state, uint8_t channel,
                                                                    posting_content_channel *out);
__attribute__((warn_unused_result)) uint8_t posting_content_route_story_of(const posting_content_state *state, uint16_t route_id, uint8_t channel);
__attribute__((warn_unused_result)) uint8_t posting_content_post_story_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                          uint8_t channel);
__attribute__((warn_unused_result)) bool posting_content_post_form_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                      posting_route_form *dest);
__attribute__((warn_unused_result)) bool posting_content_goes_bare(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_content_counts posting_content_counts_of(const posting_content_state *state);
__attribute__((warn_unused_result)) core_str_t posting_content_image_base(const posting_content_state *state);
__attribute__((warn_unused_result)) posting_pictures_list posting_content_pictures_of(const posting_content_state *state,
                                                                                      const uint8_t event_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) int64_t posting_content_since(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_picture_count(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                       posting_content_pictures *dest);
__attribute__((warn_unused_result)) posting_pictures_why posting_content_pictures_check(const posting_content_state *state,
                                                                                        const editorial_post_images_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool posting_content_picture_out(const posting_content_state *state, const posting_content_picture *picture,
                                                                     posting_route_address *dest);
__attribute__((warn_unused_result)) posting_book_names posting_content_names_lost(const posting_content_state *state,
                                                                                  const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) post_week_named posting_content_named_why(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t posting_content_role_of(const posting_content_state *state, uint32_t person);

#endif
