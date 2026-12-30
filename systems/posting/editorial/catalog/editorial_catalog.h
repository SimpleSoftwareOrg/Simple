#ifndef SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_CATALOG_H
#define SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"
#include "systems/posting/editorial/editorial_inputs/editorial_notices.h"
#include "systems/posting/editorial/editorial_inputs/editorial_inputs.h"

enum {
    EDITORIAL_POST_DRAFTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 0,
    EDITORIAL_POST_STALE = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 1,
    EDITORIAL_POST_APPROVED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 2,
    EDITORIAL_POST_SCHEDULED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 3,
    EDITORIAL_POST_REJECTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 4,
    EDITORIAL_POST_WITHDRAWN = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 5,
    EDITORIAL_PUB_DUE = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 6,
    EDITORIAL_PUB_IN_FLIGHT = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 7,
    EDITORIAL_PUB_LIVE = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 8,
    EDITORIAL_PUB_FAILED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 9,
    EDITORIAL_PUB_UNKNOWN = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 10,
    EDITORIAL_PUB_WAITS_PERSON = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 11,
    EDITORIAL_CHANNEL_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 12,
    EDITORIAL_ROUTE_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 13,
    EDITORIAL_CHANNEL_DESC = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 14,
    EDITORIAL_REJECTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 15
};

enum {
    EDITORIAL_ENTRIES = 76,
    EDITORIAL_LIBRARIES = 4,
    EDITORIAL_LANGS_BYTES = 8,
    EDITORIAL_IMAGES_MAX = 4,
    EDITORIAL_IMAGE_NAME_BYTES = 32,
    EDITORIAL_CHANNELS_MAX = 16,
    EDITORIAL_BRANDS_MAX = 8,
    EDITORIAL_KIND_MAX = 3,
    EDITORIAL_KIND_MASK_MAX = 15,
    EDITORIAL_ROUTES_MAX = 64,
    EDITORIAL_LANGS_MAX = 4,
    EDITORIAL_SERVICES_MAX = 8,
    EDITORIAL_ATTEMPTS_MAX = 100,
    EDITORIAL_HTTP_STATUS_MAX = 599,
    EDITORIAL_OUTCOME_MAX = 10,
    EDITORIAL_CHECKS_MAX = 16,
    EDITORIAL_DESC_IMAGES_MAX = 16,
    EDITORIAL_SOON_S = 10800,
    EDITORIAL_SOON_WAIT_MAX_S = 300
};

enum {
    EDITORIAL_TEXT_MAX = 8192,
    EDITORIAL_NOTE_MAX = 512,
    EDITORIAL_REMOTE_ID_MAX = 128,
    EDITORIAL_URL_MAX = 512,
    EDITORIAL_LIVE_TAIL_MAX = 640,
    EDITORIAL_ERROR_MAX = 512,
    EDITORIAL_CHANNEL_NAME_MAX = 32
};

enum {
    EDITORIAL_POST_DRAFTED_BYTES = 224,
    EDITORIAL_POST_STALE_BYTES = 32,
    EDITORIAL_POST_APPROVED_BYTES = 56,
    EDITORIAL_POST_SCHEDULED_BYTES = 32,
    EDITORIAL_POST_REJECTED_BYTES = 32,
    EDITORIAL_POST_WITHDRAWN_BYTES = 32,
    EDITORIAL_PUB_DUE_BYTES = 48,
    EDITORIAL_PUB_IN_FLIGHT_BYTES = 40,
    EDITORIAL_PUB_LIVE_BYTES = 40,
    EDITORIAL_PUB_FAILED_BYTES = 32,
    EDITORIAL_PUB_UNKNOWN_BYTES = 40,
    EDITORIAL_PUB_WAITS_PERSON_BYTES = 32,
    EDITORIAL_CHANNEL_SET_BYTES = 8,
    EDITORIAL_ROUTE_SET_BYTES = 16,
    EDITORIAL_CHANNEL_DESC_BYTES = 72,
    EDITORIAL_REJECTED_BYTES = 24
};

enum {
    EDITORIAL_POST_DRAFT = 1,
    EDITORIAL_POST_STALE_STATE = 2,
    EDITORIAL_POST_APPROVED_STATE = 3,
    EDITORIAL_POST_SCHEDULED_STATE = 4,
    EDITORIAL_POST_REJECTED_STATE = 5,
    EDITORIAL_POST_WITHDRAWN_STATE = 6
};

enum {
    EDITORIAL_PUB_DUE_STATE = 1,
    EDITORIAL_PUB_IN_FLIGHT_STATE = 2,
    EDITORIAL_PUB_LIVE_STATE = 3,
    EDITORIAL_PUB_FAILED_STATE = 4,
    EDITORIAL_PUB_UNKNOWN_STATE = 5,
    EDITORIAL_PUB_WAITS_PERSON_STATE = 6
};

enum { EDITORIAL_ORIGIN_SYSTEM = 1, EDITORIAL_ORIGIN_PERSON = 2 };

enum { EDITORIAL_FLIGHT_ACTOR_SYSTEM = 1, EDITORIAL_FLIGHT_ACTOR_WORKER = 2 };

enum { EDITORIAL_PUB_ACTOR_SYSTEM = 1, EDITORIAL_PUB_ACTOR_PERSON = 2, EDITORIAL_PUB_ACTOR_WORKER = 3 };

enum { EDITORIAL_MODE_API = 1, EDITORIAL_MODE_MANUAL = 2, EDITORIAL_MODE_DESK = 3 };

enum {
    EDITORIAL_CLASS_MANUAL = 0,
    EDITORIAL_CLASS_LISTING = 1,
    EDITORIAL_CLASS_RECORD_ONLY = 2,
    EDITORIAL_CLASS_NEITHER = 3,
    EDITORIAL_CLASS_DESK = 4
};

enum {
    EDITORIAL_IMAGE_NONE = 0,
    EDITORIAL_IMAGE_PUBLIC_HTTPS = 1,
    EDITORIAL_IMAGE_PACK = 2,
    EDITORIAL_IMAGE_PATH = 3
};

enum {
    EDITORIAL_STALE_EVENT_CHANGED = 1,
    EDITORIAL_STALE_EVENT_REMOVED = 2,
    EDITORIAL_STALE_EVENT_CANCELLED = 3,
    EDITORIAL_STALE_RULE_CHANGED = 4,
    EDITORIAL_STALE_CHANNEL_DISABLED = 5,
    EDITORIAL_STALE_PERSON_EDITS = 6
};

enum {
    EDITORIAL_POST_REJECT_DECLINED = 1,
    EDITORIAL_POST_REJECT_QUIET_DAY = 2,
    EDITORIAL_POST_REJECT_RESTRICTED_TERM = 3,
    EDITORIAL_POST_REJECT_CADENCE_LIMIT = 4
};

enum {
    EDITORIAL_WITHDRAW_PERSON = 1,
    EDITORIAL_WITHDRAW_EVENT_REMOVED = 2,
    EDITORIAL_WITHDRAW_EVENT_CANCELLED = 3,
    EDITORIAL_WITHDRAW_SUPERSEDED = 4
};

enum {
    EDITORIAL_UNKNOWN_RESTART = 1,
    EDITORIAL_UNKNOWN_LOST = 2,
    EDITORIAL_UNKNOWN_TIMEOUT = 3,
    EDITORIAL_UNKNOWN_BAD_ANSWER = 4,
    EDITORIAL_UNKNOWN_LEASE_EXPIRED = 5
};

enum {
    EDITORIAL_WAIT_MANUAL = 1,
    EDITORIAL_WAIT_UNKNOWN = 2,
    EDITORIAL_WAIT_CHALLENGE = 3,
    EDITORIAL_WAIT_AUTH_FAILED = 4,
    EDITORIAL_WAIT_DESK_CONTENT = 5
};

enum {
    EDITORIAL_REJECTED_FULL = 1,
    EDITORIAL_REJECTED_BAD_CHANNEL = 2,
    EDITORIAL_REJECTED_TOO_LONG = 3,
    EDITORIAL_REJECTED_TOO_MANY_IMAGES = 4,
    EDITORIAL_REJECTED_CUT_FIELD = 5,
    EDITORIAL_REJECTED_BAD_TRANSITION = 6,
    EDITORIAL_REJECTED_BAD_RULE = 7
};

enum {
    EDITORIAL_ROUTE_REQUIRE_NAMED = 1,
    EDITORIAL_ROUTE_EXTRA_BRANDS = 2,
    EDITORIAL_ROUTE_AUTO_SCHEDULE = 4,
    EDITORIAL_ROUTE_FLAGS_ALL = 7
};

enum {
    EDITORIAL_CHAN_CAN_EDIT = 1,
    EDITORIAL_CHAN_CAN_DELETE = 2,
    EDITORIAL_CHAN_CAN_SCHEDULE = 4,
    EDITORIAL_CHAN_TWO_STEP = 8,
    EDITORIAL_CHAN_NEEDS_TIMES = 16,
    EDITORIAL_CHAN_HAS_ALBUM = 32,
    EDITORIAL_CHAN_TEXT_UNLIMITED = 64,
    EDITORIAL_CHAN_IMAGE_UNLIMITED = 128,
    EDITORIAL_CHAN_ASKS_PICTURE = 256,
    EDITORIAL_CHAN_FLAGS_ALL = 511
};

enum {
    EDITORIAL_MEDIA_JPEG = 1,
    EDITORIAL_MEDIA_PNG = 2,
    EDITORIAL_MEDIA_WEBP = 4,
    EDITORIAL_MEDIA_ANY = 8,
    EDITORIAL_MEDIA_ALL = 15
};

typedef struct editorial_post_drafted {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    int64_t event_start_utc;
    uint32_t revision;
    uint32_t editor;
    uint16_t text_bytes;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind;
    uint8_t image_count;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t origin;
    uint8_t reserved[7];
    uint8_t source_hash[EDITORIAL_HASH_BYTES];
    char images[EDITORIAL_IMAGES_BYTES];
} editorial_post_drafted;

typedef struct editorial_post_stale {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint64_t cause_event_seq;
    uint32_t revision;
    uint8_t reason;
    uint8_t reserved[3];
} editorial_post_stale;

typedef struct editorial_post_approved {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint32_t person;
    uint8_t content_hash[EDITORIAL_HASH_BYTES];
} editorial_post_approved;

typedef struct editorial_post_scheduled {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} editorial_post_scheduled;

typedef struct editorial_post_rejected {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint32_t person;
    uint16_t note_bytes;
    uint8_t reason;
    uint8_t actor;
    uint8_t reserved[4];
} editorial_post_rejected;

typedef struct editorial_post_withdrawn {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint32_t person;
    uint16_t note_bytes;
    uint8_t reason;
    uint8_t actor;
    uint8_t reserved[4];
} editorial_post_withdrawn;

typedef struct editorial_pub_due {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint16_t attempt;
    uint8_t channel;
    uint8_t mode;
} editorial_pub_due;

typedef struct editorial_pub_in_flight {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint64_t call_seq;
    int64_t deadline_utc;
    uint32_t call;
    uint16_t attempt;
    uint8_t channel;
    uint8_t actor;
} editorial_pub_in_flight;

typedef struct editorial_pub_live {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t live_utc;
    uint32_t person;
    uint16_t remote_id_bytes;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t actor;
    uint8_t confirmed;
    uint8_t reserved[5];
} editorial_pub_live;

typedef struct editorial_pub_failed {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t person;
    uint16_t http_status;
    uint16_t error_bytes;
    uint8_t channel;
    uint8_t outcome;
    uint8_t actor;
    uint8_t retryable;
    uint8_t reserved[4];
} editorial_pub_failed;

typedef struct editorial_pub_unknown {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint64_t call_seq;
    int64_t next_check_utc;
    uint16_t http_status;
    uint8_t channel;
    uint8_t reason;
    uint8_t checks_done;
    uint8_t reserved[3];
} editorial_pub_unknown;

typedef struct editorial_pub_waits_person {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint64_t call_seq;
    uint16_t note_bytes;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[4];
} editorial_pub_waits_person;

typedef struct editorial_channel_set {
    uint8_t channel;
    uint8_t mode;
    uint8_t enabled;
    uint8_t lang_count;
    uint8_t name_bytes;
    uint8_t reserved[3];
} editorial_channel_set;

typedef struct editorial_route_set {
    uint32_t lead_s;
    uint16_t route_id;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind_mask;
    uint8_t enabled;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t flags;
    uint8_t reserved[3];
} editorial_route_set;

typedef struct editorial_channel_desc {
    uint32_t text_max_chars;
    uint32_t caption_max_chars;
    uint32_t image_max_bytes;
    uint32_t sched_min_s;
    uint32_t sched_max_s;
    uint32_t rate_per_day;
    uint32_t rate_per_hour;
    uint32_t min_gap_s;
    uint16_t flags;
    uint16_t media_formats;
    uint16_t title_max_chars;
    uint16_t hashtag_max;
    uint16_t image_min_width;
    uint16_t image_min_height;
    uint16_t aspect_min_x1000;
    uint16_t aspect_max_x1000;
    uint16_t aspect_pref_x1000;
    uint8_t channel;
    uint8_t mode;
    uint8_t outcome_class;
    uint8_t service;
    uint8_t enabled;
    uint8_t image_rule;
    uint8_t image_min;
    uint8_t image_max;
    uint8_t lang_count;
    uint8_t name_bytes;
    char langs[EDITORIAL_LANGS_BYTES];
    uint8_t reserved[4];
} editorial_channel_desc;

typedef struct editorial_rejected {
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t reason;
    uint8_t reserved[7];
} editorial_rejected;

_Static_assert(sizeof(editorial_post_drafted) == EDITORIAL_POST_DRAFTED_BYTES, "editorial.post_drafted is 224 bytes");
_Static_assert(sizeof(editorial_post_stale) == EDITORIAL_POST_STALE_BYTES, "editorial.post_stale is 32 bytes");
_Static_assert(sizeof(editorial_post_approved) == EDITORIAL_POST_APPROVED_BYTES, "editorial.post_approved is 56 bytes");
_Static_assert(sizeof(editorial_post_scheduled) == EDITORIAL_POST_SCHEDULED_BYTES, "editorial.post_scheduled is 32 bytes");
_Static_assert(sizeof(editorial_post_rejected) == EDITORIAL_POST_REJECTED_BYTES, "editorial.post_rejected is 32 bytes");
_Static_assert(sizeof(editorial_post_withdrawn) == EDITORIAL_POST_WITHDRAWN_BYTES, "editorial.post_withdrawn is 32 bytes");
_Static_assert(sizeof(editorial_pub_due) == EDITORIAL_PUB_DUE_BYTES, "editorial.pub_due is 48 bytes");
_Static_assert(sizeof(editorial_pub_in_flight) == EDITORIAL_PUB_IN_FLIGHT_BYTES, "editorial.pub_in_flight is 40 bytes");
_Static_assert(sizeof(editorial_pub_live) == EDITORIAL_PUB_LIVE_BYTES, "editorial.pub_live is 40 bytes");
_Static_assert(sizeof(editorial_pub_failed) == EDITORIAL_PUB_FAILED_BYTES, "editorial.pub_failed is 32 bytes");
_Static_assert(sizeof(editorial_pub_unknown) == EDITORIAL_PUB_UNKNOWN_BYTES, "editorial.pub_unknown is 40 bytes");
_Static_assert(sizeof(editorial_pub_waits_person) == EDITORIAL_PUB_WAITS_PERSON_BYTES, "editorial.pub_waits_person is 32 bytes");
_Static_assert(sizeof(editorial_channel_set) == EDITORIAL_CHANNEL_SET_BYTES, "editorial.channel_set is 8 bytes");
_Static_assert(sizeof(editorial_route_set) == EDITORIAL_ROUTE_SET_BYTES, "editorial.route_set is 16 bytes");
_Static_assert(sizeof(editorial_channel_desc) == EDITORIAL_CHANNEL_DESC_BYTES, "editorial.channel_desc is 72 bytes");
_Static_assert(sizeof(editorial_rejected) == EDITORIAL_REJECTED_BYTES, "editorial.rejected is 24 bytes");

extern const ev_entry editorial_post_drafted_entry;
extern const ev_entry editorial_post_stale_entry;
extern const ev_entry editorial_post_approved_entry;
extern const ev_entry editorial_post_scheduled_entry;
extern const ev_entry editorial_post_rejected_entry;
extern const ev_entry editorial_post_withdrawn_entry;
extern const ev_entry editorial_pub_due_entry;
extern const ev_entry editorial_pub_in_flight_entry;
extern const ev_entry editorial_pub_live_entry;
extern const ev_entry editorial_pub_failed_entry;
extern const ev_entry editorial_pub_unknown_entry;
extern const ev_entry editorial_pub_waits_person_entry;
extern const ev_entry editorial_channel_set_entry;
extern const ev_entry editorial_route_set_entry;
extern const ev_entry editorial_channel_desc_entry;
extern const ev_entry editorial_rejected_entry;
extern const ev_entry editorial_pub_follow_op_entry;
extern const ev_entry editorial_pub_follow_alert_entry;
extern const ev_entry editorial_pub_follow_closed_entry;
extern const ev_entry editorial_draft_wanted_entry;
extern const ev_entry editorial_edit_wanted_entry;
extern const ev_entry editorial_approve_wanted_entry;
extern const ev_entry editorial_reject_wanted_entry;
extern const ev_entry editorial_withdraw_wanted_entry;
extern const ev_entry editorial_stale_wanted_entry;
extern const ev_entry editorial_schedule_wanted_entry;
extern const ev_entry editorial_pub_due_wanted_entry;
extern const ev_entry editorial_pub_flight_report_entry;
extern const ev_entry editorial_pub_live_report_entry;
extern const ev_entry editorial_pub_failed_report_entry;
extern const ev_entry editorial_pub_unknown_report_entry;
extern const ev_entry editorial_pub_wait_report_entry;
extern const ev_entry editorial_rule_zone_set_entry;
extern const ev_entry editorial_rule_cadence_set_entry;
extern const ev_entry editorial_rule_quiet_date_set_entry;
extern const ev_entry editorial_rule_quiet_date_removed_entry;
extern const ev_entry editorial_rule_term_added_entry;
extern const ev_entry editorial_rule_term_removed_entry;
extern const ev_entry editorial_rule_slot_set_entry;
extern const ev_entry editorial_rule_slot_removed_entry;
extern const ev_entry editorial_post_missed_entry;
extern const ev_entry editorial_missed_limit_set_entry;
extern const ev_entry editorial_schedule_checked_entry;
extern const ev_entry editorial_pub_due_checked_entry;
extern const ev_entry editorial_planning_window_set_entry;
extern const ev_entry editorial_pub_attention_needed_entry;
extern const ev_entry editorial_route_ids_set_entry;
extern const ev_entry editorial_image_base_set_entry;
extern const ev_entry editorial_rule_week_batch_set_entry;
extern const ev_entry editorial_week_batch_released_entry;
extern const ev_entry editorial_route_story_set_entry;
extern const ev_entry editorial_route_form_set_entry;
extern const ev_entry editorial_image_form_set_entry;
extern const ev_entry editorial_post_images_set_entry;
extern const ev_entry editorial_notices_set_entry;
extern const ev_entry editorial_notice_wanted_entry;
extern const ev_entry editorial_notices_told_entry;
extern const ev_entry editorial_channel_account_entry;
extern const ev_catalog editorial_catalog;

#include "systems/posting/editorial/catalog/editorial_posting.h"
#include "systems/posting/editorial/catalog/editorial_names.h"
#include "systems/posting/editorial/catalog/editorial_switch.h"
#include "systems/posting/editorial/editorial_follow/editorial_follow.h"

#endif
