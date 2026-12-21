#ifndef SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_INPUTS_H
#define SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_INPUTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EDITORIAL_DRAFT_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 16,
    EDITORIAL_EDIT_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 17,
    EDITORIAL_APPROVE_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 18,
    EDITORIAL_REJECT_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 19,
    EDITORIAL_WITHDRAW_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 20,
    EDITORIAL_STALE_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 21,
    EDITORIAL_SCHEDULE_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 22,
    EDITORIAL_PUB_DUE_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 23,
    EDITORIAL_PUB_FLIGHT_REPORT = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 24,
    EDITORIAL_PUB_LIVE_REPORT = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 25,
    EDITORIAL_PUB_FAILED_REPORT = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 26,
    EDITORIAL_PUB_UNKNOWN_REPORT = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 27,
    EDITORIAL_PUB_WAIT_REPORT = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 28,
    EDITORIAL_RULE_ZONE_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 29,
    EDITORIAL_RULE_CADENCE_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 30,
    EDITORIAL_RULE_QUIET_DATE_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 31,
    EDITORIAL_RULE_QUIET_DATE_REMOVED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 32,
    EDITORIAL_RULE_TERM_ADDED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 33,
    EDITORIAL_RULE_TERM_REMOVED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 34,
    EDITORIAL_RULE_SLOT_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 35,
    EDITORIAL_RULE_SLOT_REMOVED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 36,
    EDITORIAL_POST_MISSED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 37,
    EDITORIAL_MISSED_LIMIT_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 38,
    EDITORIAL_SCHEDULE_CHECKED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 39,
    EDITORIAL_PUB_DUE_CHECKED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 40,
    EDITORIAL_CLOCK_TICK = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 41,
    EDITORIAL_CLOCK_WAKE = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 42,
    EDITORIAL_PLANNING_WINDOW_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 43,
    EDITORIAL_PUB_ATTENTION_NEEDED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 44,
    EDITORIAL_ROUTE_IDS_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 45,
    EDITORIAL_IMAGE_BASE_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 46,
    EDITORIAL_RULE_WEEK_BATCH_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 61,
    EDITORIAL_WEEK_BATCH_RELEASED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 62
};

enum {
    EDITORIAL_ROUTE_IDS_MAX = 4,
    EDITORIAL_ROUTE_ID_BYTES_MAX = 64,
    EDITORIAL_ROUTE_IDS_TAIL_MAX = 256,
    EDITORIAL_IMAGE_BASE_MAX = 256
};

enum {
    EDITORIAL_ROUTE_ID_NONE = 0,
    EDITORIAL_ROUTE_ID_CHAT = 1,
    EDITORIAL_ROUTE_ID_PAGE = 2,
    EDITORIAL_ROUTE_ID_ACCOUNT = 3,
    EDITORIAL_ROUTE_ID_LOCATION = 4,
    EDITORIAL_ROUTE_ID_MEMBER = 5,
    EDITORIAL_ROUTE_ID_CHANNEL = 6,
    EDITORIAL_ROUTE_ID_USER = 7,
    EDITORIAL_ROUTE_ID_OTHER = 8,
    EDITORIAL_ROUTE_ID_KIND_MAX = 8
};

enum {
    EDITORIAL_RULE_OFFSET_LIMIT_S = 64800,
    EDITORIAL_RULE_MONTH_MAX = 12,
    EDITORIAL_RULE_HOUR_MAX = 23,
    EDITORIAL_RULE_MINUTE_MAX = 59,
    EDITORIAL_RULE_WEEKDAYS_MASK = 127,
    EDITORIAL_RULE_DAY_MAX = 84005,
    EDITORIAL_RULE_TERM_MAX = 64,
    EDITORIAL_MISSED_LIMIT_MIN_S = 60,
    EDITORIAL_MISSED_LIMIT_MAX_S = 604800,
    EDITORIAL_PLANNING_WINDOW_MIN_DAYS = 1,
    EDITORIAL_PLANNING_WINDOW_DEFAULT_DAYS = 30,
    EDITORIAL_PLANNING_WINDOW_MAX_DAYS = 365
};

enum {
    EDITORIAL_ATTENTION_EVENT_CHANGED = 1,
    EDITORIAL_ATTENTION_EVENT_REMOVED = 2,
    EDITORIAL_ATTENTION_EVENT_CANCELLED = 3,
    EDITORIAL_ATTENTION_EVENT_HIDDEN = 4
};

enum {
    EDITORIAL_DRAFT_WANTED_BYTES = 232,
    EDITORIAL_APPROVE_WANTED_BYTES = 64,
    EDITORIAL_NOTE_WANTED_BYTES = 32,
    EDITORIAL_STALE_WANTED_BYTES = 32,
    EDITORIAL_SCHEDULE_WANTED_BYTES = 32,
    EDITORIAL_PUB_DUE_WANTED_BYTES = 56,
    EDITORIAL_PUB_FLIGHT_REPORT_BYTES = 48,
    EDITORIAL_PUB_LIVE_REPORT_BYTES = 40,
    EDITORIAL_PUB_FAILED_REPORT_BYTES = 32,
    EDITORIAL_PUB_UNKNOWN_REPORT_BYTES = 40,
    EDITORIAL_PUB_WAIT_REPORT_BYTES = 32,
    EDITORIAL_RULE_ZONE_SET_BYTES = 16,
    EDITORIAL_RULE_CADENCE_SET_BYTES = 16,
    EDITORIAL_RULE_QUIET_DATE_BYTES = 4,
    EDITORIAL_RULE_TERM_BYTES = 8,
    EDITORIAL_RULE_SLOT_SET_BYTES = 32,
    EDITORIAL_RULE_SLOT_REMOVED_BYTES = 24,
    EDITORIAL_POST_MISSED_BYTES = 32,
    EDITORIAL_MISSED_LIMIT_SET_BYTES = 8,
    EDITORIAL_PLANNING_WINDOW_SET_BYTES = 8,
    EDITORIAL_PUB_ATTENTION_BYTES = 40,
    EDITORIAL_ROUTE_IDS_SET_BYTES = 16,
    EDITORIAL_IMAGE_BASE_SET_BYTES = 8,
    EDITORIAL_RULE_WEEK_BATCH_BYTES = 8,
    EDITORIAL_WEEK_BATCH_RELEASED_BYTES = 12
};

typedef struct editorial_draft_wanted {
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
    uint8_t actor;
    uint8_t actor_pad[7];
} editorial_draft_wanted;

typedef struct editorial_approve_wanted {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint32_t person;
    uint8_t content_hash[EDITORIAL_HASH_BYTES];
    uint16_t cut_mask;
    uint8_t actor;
    uint8_t reserved[5];
} editorial_approve_wanted;

typedef struct editorial_note_wanted {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint32_t person;
    uint16_t note_bytes;
    uint8_t reason;
    uint8_t actor;
    uint8_t sender;
    uint8_t reserved[3];
} editorial_note_wanted;

typedef struct editorial_stale_wanted {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint64_t cause_event_seq;
    uint32_t revision;
    uint8_t reason;
    uint8_t actor;
    uint8_t reserved[2];
} editorial_stale_wanted;

typedef struct editorial_schedule_wanted {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t actor;
    uint8_t reserved[2];
} editorial_schedule_wanted;

typedef struct editorial_pub_due_wanted {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint16_t attempt;
    uint8_t channel;
    uint8_t mode;
    uint8_t actor;
    uint8_t reserved[7];
} editorial_pub_due_wanted;

typedef struct editorial_pub_flight_report {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint64_t call_seq;
    int64_t deadline_utc;
    uint32_t call;
    uint16_t attempt;
    uint8_t channel;
    uint8_t actor;
    uint8_t sender;
    uint8_t reserved[7];
} editorial_pub_flight_report;

typedef struct editorial_pub_live_report {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t live_utc;
    uint32_t person;
    uint16_t remote_id_bytes;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t actor;
    uint8_t confirmed;
    uint8_t sender;
    uint8_t reserved[4];
} editorial_pub_live_report;

typedef struct editorial_pub_failed_report {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t person;
    uint16_t http_status;
    uint16_t error_bytes;
    uint8_t channel;
    uint8_t outcome;
    uint8_t actor;
    uint8_t retryable;
    uint8_t sender;
    uint8_t reserved[3];
} editorial_pub_failed_report;

typedef struct editorial_pub_unknown_report {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint64_t call_seq;
    int64_t next_check_utc;
    uint16_t http_status;
    uint8_t channel;
    uint8_t reason;
    uint8_t checks_done;
    uint8_t sender;
    uint8_t reserved[2];
} editorial_pub_unknown_report;

typedef struct editorial_pub_wait_report {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint64_t call_seq;
    uint16_t note_bytes;
    uint8_t channel;
    uint8_t reason;
    uint8_t sender;
    uint8_t reserved[3];
} editorial_pub_wait_report;

typedef struct editorial_rule_zone_set {
    int32_t std_offset_s;
    int32_t dst_offset_s;
    uint8_t dst_start_month;
    uint8_t dst_start_hour_utc;
    uint8_t dst_end_month;
    uint8_t dst_end_hour_utc;
    uint8_t reserved[4];
} editorial_rule_zone_set;

typedef struct editorial_rule_cadence_set {
    uint32_t lead_s;
    uint32_t min_gap_s;
    uint16_t max_per_day;
    uint8_t channel;
    uint8_t pref_hour;
    uint8_t pref_minute;
    uint8_t quiet_weekdays;
    uint8_t forbid_prices;
    uint8_t order_rank;
} editorial_rule_cadence_set;

typedef struct editorial_rule_quiet_date {
    int32_t local_day;
} editorial_rule_quiet_date;

typedef struct editorial_rule_term {
    uint8_t term_bytes;
    uint8_t reserved[7];
} editorial_rule_term;

typedef struct editorial_rule_slot_set {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint8_t channel;
    uint8_t reserved[7];
} editorial_rule_slot_set;

typedef struct editorial_rule_slot_removed {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t channel;
    uint8_t reserved[7];
} editorial_rule_slot_removed;

typedef struct editorial_post_missed {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} editorial_post_missed;

typedef struct editorial_missed_limit_set {
    uint32_t limit_s;
    uint8_t reserved[4];
} editorial_missed_limit_set;

typedef struct editorial_planning_window_set {
    uint16_t days_before;
    uint8_t reserved[6];
} editorial_planning_window_set;

typedef struct editorial_pub_attention {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[2];
} editorial_pub_attention;

typedef struct editorial_route_ids_set {
    uint16_t route_id;
    uint8_t channel;
    uint8_t id_count;
    uint8_t kinds[EDITORIAL_ROUTE_IDS_MAX];
    uint8_t len_0;
    uint8_t len_1;
    uint8_t len_2;
    uint8_t len_3;
    uint8_t reserved[4];
} editorial_route_ids_set;

typedef struct editorial_image_base_set {
    uint16_t base_bytes;
    uint8_t reserved[6];
} editorial_image_base_set;

typedef struct editorial_rule_week_batch {
    uint8_t channel;
    uint8_t enabled;
    uint8_t reserved[6];
} editorial_rule_week_batch;

typedef struct editorial_week_batch_released {
    int32_t week_day;
    uint16_t total;
    uint16_t left_out;
    uint8_t channel;
    uint8_t reserved[3];
} editorial_week_batch_released;

_Static_assert(sizeof(editorial_draft_wanted) == EDITORIAL_DRAFT_WANTED_BYTES, "editorial.draft_wanted is 232 bytes");
_Static_assert(sizeof(editorial_approve_wanted) == EDITORIAL_APPROVE_WANTED_BYTES,
               "editorial.approve_wanted is 64 bytes");
_Static_assert(sizeof(editorial_note_wanted) == EDITORIAL_NOTE_WANTED_BYTES, "editorial.reject_wanted is 32 bytes");
_Static_assert(sizeof(editorial_stale_wanted) == EDITORIAL_STALE_WANTED_BYTES, "editorial.stale_wanted is 32 bytes");
_Static_assert(sizeof(editorial_schedule_wanted) == EDITORIAL_SCHEDULE_WANTED_BYTES,
               "editorial.schedule_wanted is 32 bytes");
_Static_assert(sizeof(editorial_pub_due_wanted) == EDITORIAL_PUB_DUE_WANTED_BYTES,
               "editorial.pub_due_wanted is 56 bytes");
_Static_assert(sizeof(editorial_pub_flight_report) == EDITORIAL_PUB_FLIGHT_REPORT_BYTES,
               "editorial.pub_flight_report is 48 bytes");
_Static_assert(sizeof(editorial_pub_live_report) == EDITORIAL_PUB_LIVE_REPORT_BYTES,
               "editorial.pub_live_report is 40 bytes");
_Static_assert(sizeof(editorial_pub_failed_report) == EDITORIAL_PUB_FAILED_REPORT_BYTES,
               "editorial.pub_failed_report is 32 bytes");
_Static_assert(sizeof(editorial_pub_unknown_report) == EDITORIAL_PUB_UNKNOWN_REPORT_BYTES,
               "editorial.pub_unknown_report is 40 bytes");
_Static_assert(sizeof(editorial_pub_wait_report) == EDITORIAL_PUB_WAIT_REPORT_BYTES,
               "editorial.pub_wait_report is 32 bytes");
_Static_assert(sizeof(editorial_rule_zone_set) == EDITORIAL_RULE_ZONE_SET_BYTES,
               "editorial.rule_zone_set is 16 bytes");
_Static_assert(sizeof(editorial_rule_cadence_set) == EDITORIAL_RULE_CADENCE_SET_BYTES,
               "editorial.rule_cadence_set is 16 bytes");
_Static_assert(sizeof(editorial_rule_quiet_date) == EDITORIAL_RULE_QUIET_DATE_BYTES,
               "editorial.rule_quiet_date is 4 bytes");
_Static_assert(sizeof(editorial_rule_term) == EDITORIAL_RULE_TERM_BYTES, "editorial.rule_term is 8 bytes");
_Static_assert(sizeof(editorial_rule_slot_set) == EDITORIAL_RULE_SLOT_SET_BYTES,
               "editorial.rule_slot_set is 32 bytes");
_Static_assert(sizeof(editorial_rule_slot_removed) == EDITORIAL_RULE_SLOT_REMOVED_BYTES,
               "editorial.rule_slot_removed is 24 bytes");
_Static_assert(sizeof(editorial_post_missed) == EDITORIAL_POST_MISSED_BYTES, "editorial.post_missed is 32 bytes");
_Static_assert(sizeof(editorial_missed_limit_set) == EDITORIAL_MISSED_LIMIT_SET_BYTES,
               "editorial.missed_limit_set is 8 bytes");
_Static_assert(sizeof(editorial_planning_window_set) == EDITORIAL_PLANNING_WINDOW_SET_BYTES,
               "editorial.planning_window_set is 8 bytes");
_Static_assert(sizeof(editorial_pub_attention) == EDITORIAL_PUB_ATTENTION_BYTES,
               "editorial.pub_attention_needed is 40 bytes");
_Static_assert(sizeof(editorial_route_ids_set) == EDITORIAL_ROUTE_IDS_SET_BYTES,
               "editorial.route_ids_set is 16 bytes");
_Static_assert(sizeof(editorial_image_base_set) == EDITORIAL_IMAGE_BASE_SET_BYTES,
               "editorial.image_base_set is 8 bytes");
_Static_assert(sizeof(editorial_rule_week_batch) == EDITORIAL_RULE_WEEK_BATCH_BYTES,
               "editorial.rule_week_batch_set is 8 bytes");
_Static_assert(sizeof(editorial_week_batch_released) == EDITORIAL_WEEK_BATCH_RELEASED_BYTES,
               "editorial.week_batch_released is 12 bytes");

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

#endif
