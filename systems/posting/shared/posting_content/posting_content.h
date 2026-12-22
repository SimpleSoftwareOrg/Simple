#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_POSTING_CONTENT_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_POSTING_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/post/post.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_approval/posting_button.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"
#include "systems/posting/shared/posting_roles/posting_roles.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    POSTING_CONTENT_POSTS_CAP = 128,
    POSTING_CONTENT_PUBS_CAP = 128,
    POSTING_CONTENT_EVENTS_CAP = 64,
    POSTING_CONTENT_ROUTES_CAP = EDITORIAL_ROUTES_MAX,
    POSTING_CONTENT_CHANNELS_CAP = EDITORIAL_CHANNELS_MAX,
    POSTING_CONTENT_IMAGES_MAX = EDITORIAL_IMAGES_MAX,
    POSTING_CONTENT_ROUTE_IDS_MAX = EDITORIAL_ROUTE_IDS_MAX,
    POSTING_CONTENT_EDIT_WITH_EVENT = 1,
    POSTING_CONTENT_EDIT_WITHOUT_EVENT = 2,
    POSTING_CONTENT_ROUTE_ID_BYTES = EDITORIAL_ROUTE_ID_BYTES_MAX,
    POSTING_CONTENT_IMAGE_BASE_MAX = EDITORIAL_IMAGE_BASE_MAX,
    POSTING_CONTENT_SLUG_BYTES = POSTING_BUTTON_SLUG_MAX,
    POSTING_CONTENT_BUTTON_BYTES = POSTING_BUTTON_ADDRESS_MAX
};

enum {
    POSTING_CONTENT_STATUS_PUBLISHED = 1,
    POSTING_CONTENT_STATUS_COMPLETED = 2,
    POSTING_CONTENT_STATUS_CANCELLED = 3,
    POSTING_CONTENT_SERVICE_WITH_EVENT = 3
};

typedef struct posting_content_route_id {
    uint8_t kind;
    uint8_t len;
    uint8_t reserved[6];
    char value[POSTING_CONTENT_ROUTE_ID_BYTES];
} posting_content_route_id;

typedef struct posting_content_route_ids {
    uint8_t present;
    uint8_t count;
    uint8_t channel;
    uint8_t reserved;
    uint16_t route_id;
    uint8_t pad[2];
    posting_content_route_id items[POSTING_CONTENT_ROUTE_IDS_MAX];
} posting_content_route_ids;

typedef struct posting_content_route_entry {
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
} posting_content_route_entry;

typedef struct posting_content_channel {
    editorial_channel_desc desc;
    uint8_t has_desc;
    uint8_t has_set;
    uint8_t mode;
    uint8_t enabled;
    uint8_t reserved[4];
} posting_content_channel;

typedef struct posting_content_post {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t approved_hash[EDITORIAL_HASH_BYTES];
    uint64_t order;
    uint64_t final_order;
    int64_t event_start_utc;
    uint32_t revision;
    uint16_t text_bytes;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind;
    uint8_t image_count;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t state;
    uint8_t has_approval;
    uint8_t used;
    uint8_t lost_why;
    char images[EDITORIAL_IMAGES_BYTES];
    char text[EDITORIAL_TEXT_MAX];
    posting_content_button approved_button;
    uint8_t approval_form;
    uint8_t button_known;
    uint8_t is_live;
    uint8_t older_live;
    uint8_t reserved;
} posting_content_post;

typedef struct posting_content_pub {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint64_t order;
    uint64_t final_order;
    uint32_t revision;
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t mode;
    uint8_t state;
    uint8_t retryable;
    uint8_t is_final;
    uint8_t used;
    uint8_t reserved[4];
    char remote_id[EDITORIAL_REMOTE_ID_MAX];
} posting_content_pub;

typedef struct posting_content_event {
    uint8_t event_id[CALENDAR_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint64_t order;
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t name_len;
    uint8_t status;
    uint8_t has_core;
    uint8_t has_name;
    uint8_t has_content;
    uint8_t has_tickets;
    uint8_t has_images;
    uint8_t tickets_count;
    uint8_t tickets_cut;
    uint8_t images_count;
    uint8_t images_cut;
    uint8_t used;
    uint8_t slug_len;
    uint8_t reserved[3];
    char name[CALENDAR_TEXT_MAX];
    char slug[POSTING_CONTENT_SLUG_BYTES];
    char djs[CALENDAR_DJS_MAX];
    char description_en[CALENDAR_DESCRIPTION_EN_MAX];
    char description_bg[CALENDAR_DESCRIPTION_BG_MAX];
    char short_description_en[CALENDAR_SHORT_DESCRIPTION_EN_MAX];
    char short_description_bg[CALENDAR_SHORT_DESCRIPTION_BG_MAX];
    char dress_code[CALENDAR_DRESS_CODE_MAX];
    char dress_code_bg[CALENDAR_DRESS_CODE_BG_MAX];
    calendar_ticket_row tickets[CALENDAR_TICKETS_MAX];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
} posting_content_event;

typedef struct posting_content_state {
    posting_content_post posts[POSTING_CONTENT_POSTS_CAP];
    posting_content_pub pubs[POSTING_CONTENT_PUBS_CAP];
    posting_content_event events[POSTING_CONTENT_EVENTS_CAP];
    posting_content_channel channels[POSTING_CONTENT_CHANNELS_CAP];
    posting_content_route_entry routes[POSTING_CONTENT_ROUTES_CAP];
    posting_content_route_ids channel_route_ids[POSTING_CONTENT_CHANNELS_CAP];
    posting_content_route_ids route_slot_ids[POSTING_CONTENT_ROUTES_CAP];
    uint8_t route_story[POSTING_CONTENT_ROUTES_CAP];
    uint8_t channel_story[POSTING_CONTENT_CHANNELS_CAP];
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
    char image_base[POSTING_CONTENT_IMAGE_BASE_MAX];
    posting_roles_row roles[POSTING_ROLES_CAP];
    posting_event_times times;
    posting_pictures_book pictures;
} posting_content_state;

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
    core_str_t text;
    core_str_t remote_id;
    core_str_t event_title;
    core_str_t event_slug;
    int64_t event_start_utc;
    int64_t event_end_utc;
    int32_t start_offset_s;
    int32_t end_offset_s;
    editorial_channel_desc desc;
    posting_content_image images[POSTING_CONTENT_IMAGES_MAX];
    posting_content_route_ids route_ids;
} posting_content_view;

typedef struct posting_content_pictures {
    uint8_t named;
    uint8_t ready;
} posting_content_pictures;

typedef struct posting_content_approval {
    int64_t written_start_utc;
    int64_t event_start_utc;
    uint32_t revision;
    uint8_t send_why;
    uint8_t edit_why;
    uint8_t event_why;
    uint8_t lost_why;
    uint8_t has_hash;
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_content_button approved;
    posting_content_button current;
    uint8_t for_edit;
    uint8_t button_known;
    uint8_t older_live;
    uint8_t is_live;
    uint8_t pictures_why;
    uint8_t picture_count;
    uint8_t picture_max;
    uint8_t reserved[2];
} posting_content_approval;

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

typedef struct posting_content_shape_req {
    char *text_buf;
    size_t text_cap;
    char *title_buf;
    size_t title_cap;
    post_image_choice *images;
    size_t images_cap;
    post_ticket_row *ticket_work;
    size_t ticket_work_cap;
    post_image_row *image_work;
    size_t image_work_cap;
    post_event *event_work;
    post_limits *limits_work;
    uint8_t show_prices;
    uint8_t require_variant;
    uint8_t reserved[6];
} posting_content_shape_req;

typedef struct posting_content_shape_out {
    post_text_result text_result;
    post_text_result title_result;
    post_image_result image_result;
    uint8_t has_text;
    uint8_t has_title;
    uint8_t has_images;
    uint8_t reserved[5];
} posting_content_shape_out;

typedef struct posting_content_desk_data {
    core_str_t post_text;
    core_str_t title;
    core_str_t short_text;
    core_str_t lineup;
    core_str_t dress_code;
    const calendar_ticket_row *tickets;
    uint8_t ticket_count;
    uint8_t use_bg;
    uint8_t has_start_local;
    uint8_t has_end_local;
    uint8_t reserved[4];
    post_local_date start_local;
    post_local_date end_local;
} posting_content_desk_data;

_Static_assert(sizeof(posting_content_state) <= EV_MAX_STATE_BYTES, "posting_content_state fits EV_MAX_STATE_BYTES");

extern const ev_module posting_content_module;

bool posting_content_lookup(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                            posting_content_view *out);
bool posting_content_desk_facts(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                posting_content_desk_data *out);
bool posting_content_post_hash(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               uint32_t revision, uint8_t out_hash[EDITORIAL_HASH_BYTES]);
bool posting_content_approval_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                 posting_content_approval *out);
core_str_t posting_content_find_route_id(const posting_content_view *view, uint8_t kind);
bool posting_content_channel_of(const posting_content_state *state, uint8_t channel,
                                posting_content_channel *out);
bool posting_content_route_ids_of(const posting_content_state *state, uint8_t channel,
                                  posting_content_route_ids *out);
uint8_t posting_content_route_story_of(const posting_content_state *state, uint16_t route_id, uint8_t channel);
uint8_t posting_content_post_story_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel);
bool posting_content_shape(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                           const posting_content_shape_req *req, posting_content_shape_out *out);
posting_content_counts posting_content_counts_of(const posting_content_state *state);
core_str_t posting_content_image_base(const posting_content_state *state);
posting_pictures_list posting_content_pictures_of(const posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]);
bool posting_content_picture_count(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                   posting_content_pictures *dest);
posting_pictures_why posting_content_pictures_check(const posting_content_state *state, const editorial_post_images_set *event,
                                                    ev_bytes tail);
uint8_t posting_content_role_of(const posting_content_state *state, uint32_t person);

#endif
