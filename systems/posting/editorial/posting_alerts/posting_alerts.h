#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_POSTING_ALERTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_POSTING_ALERTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_plans/posting_plans.h"

enum {
    POSTING_ALERTS_CAP = 512,
    POSTING_ALERTS_LINKS = 1024,
    POSTING_ALERTS_RECORD_BYTES = 88,
    POSTING_ALERTS_LINK_BYTES = 56,
    POSTING_ALERTS_STATE_BYTES = 233544
};

enum {
    POSTING_ALERT_DRAFT_WAIT = 1,
    POSTING_ALERT_PUB_WAIT = 2,
    POSTING_ALERT_UNKNOWN_GAVE_UP = 3,
    POSTING_ALERT_CHANNEL_HALTED = 4,
    POSTING_ALERT_REFRESH_FAILED = 5,
    POSTING_ALERT_POST_GONE = 6,
    POSTING_ALERT_REJECTED_AFTER = 7,
    POSTING_ALERT_MANUAL_PACK = 8,
    POSTING_ALERT_DESK_JOB = 9,
    POSTING_ALERT_DESK_STOPPED = 10,
    POSTING_ALERT_PUB_ATTENTION = 11,
    POSTING_ALERT_WEEK_BATCH_INCOMPLETE = 12,
    POSTING_ALERT_POST_MISSED = 13,
    POSTING_ALERT_APPROVAL_LOST = 14,
    POSTING_ALERT_MAX = 14
};

enum { POSTING_ALERT_MISSED_SERVER_DOWN = 1, POSTING_ALERT_MISSED_LATE = 2 };

enum { POSTING_ALERT_REASON_ADDRESS = 9 };

enum {
    POSTING_ALERT_SEVERITY_INFO = 1,
    POSTING_ALERT_SEVERITY_PERSON = 2
};

enum {
    POSTING_ALERT_LINK_PUB = 1,
    POSTING_ALERT_LINK_JOB = 2
};

typedef struct posting_alert_record {
    int64_t first_us;
    int64_t last_us;
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t count;
    uint8_t channel;
    uint8_t kind;
    uint8_t reason;
    uint8_t severity;
    uint8_t active;
    uint8_t reserved;
    uint16_t site_id;
    uint32_t person;
    int32_t week_day;
    uint16_t left_out;
    uint16_t total;
    int64_t due_utc;
    uint32_t limit_s;
    uint16_t http_status;
    uint8_t reserved_tail[2];
} posting_alert_record;

typedef struct posting_alert_link {
    uint8_t key[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t kind;
    uint8_t used;
    uint8_t reserved[6];
} posting_alert_link;

typedef struct posting_alert_action {
    const char *name;
    uint8_t arg;
    uint8_t reserved[7];
} posting_alert_action;

typedef struct posting_alerts_need_cursor {
    int64_t first_us;
    uint16_t site_id;
    uint8_t reason;
    uint8_t active;
} posting_alerts_need_cursor;

typedef struct posting_alerts_state {
    posting_alert_record records[POSTING_ALERTS_CAP];
    posting_alert_link links[POSTING_ALERTS_LINKS];
    uint32_t dropped;
    uint32_t unapplied;
    uint32_t link_count;
    uint32_t link_head;
    int64_t started_us;
    uint32_t missed_limit_s;
    uint16_t switched_on;
    uint8_t has_started;
    uint8_t reserved;
    uint16_t site_ids[EDITORIAL_CHANNELS_MAX];
    posting_plans plans;
} posting_alerts_state;

_Static_assert(sizeof(posting_alert_record) == POSTING_ALERTS_RECORD_BYTES, "an alert record is 88 bytes");
_Static_assert(offsetof(posting_alert_record, subject) == 16, "alert subject is at 16");
_Static_assert(offsetof(posting_alert_record, post_id) == 32, "alert post id is at 32");
_Static_assert(offsetof(posting_alert_record, count) == 48, "alert count is at 48");
_Static_assert(offsetof(posting_alert_record, active) == 56, "alert active is at 56");
_Static_assert(offsetof(posting_alert_record, site_id) == 58, "alert site id is at 58");
_Static_assert(offsetof(posting_alert_record, person) == 60, "alert person is at 60");
_Static_assert(offsetof(posting_alert_record, week_day) == 64, "alert week_day is at 64");
_Static_assert(offsetof(posting_alert_record, left_out) == 68, "alert left_out is at 68");
_Static_assert(offsetof(posting_alert_record, total) == 70, "alert total is at 70");
_Static_assert(sizeof(posting_alert_link) == POSTING_ALERTS_LINK_BYTES, "an alert link is 56 bytes");
_Static_assert(sizeof(posting_alerts_state) == POSTING_ALERTS_STATE_BYTES, "posting alerts state is 233544 bytes");
_Static_assert(offsetof(posting_alert_record, due_utc) == 72, "alert due time is at 72");
_Static_assert(offsetof(posting_alerts_state, site_ids) == 102432, "alert site map is at 102432");
_Static_assert(POSTING_ALERTS_STATE_BYTES <= EV_MAX_STATE_BYTES, "posting alerts state fits the runtime cap");

extern const ev_module posting_alerts_module;

void posting_alerts_init(posting_alerts_state *state);
bool posting_alerts_fold(posting_alerts_state *state, const ev_head *head, const void *payload);
uint32_t posting_alerts_active(const posting_alerts_state *state);
uint32_t posting_alerts_dropped(const posting_alerts_state *state);
uint32_t posting_alerts_unapplied(const posting_alerts_state *state);
uint8_t posting_alerts_severity(uint8_t kind);
const char *posting_alerts_kind_name(uint8_t kind);
uint8_t posting_alerts_stop_kind(uint8_t kind);
const char *posting_alerts_reason_text(uint8_t kind, uint8_t reason);
const char *posting_alerts_advice(uint8_t kind);
const char *posting_alerts_stop_action_text(uint8_t reason);
uint16_t posting_alerts_site_of(const posting_alerts_state *state, uint8_t channel);
posting_alert_action posting_alerts_action(uint8_t kind, uint8_t reason, bool has_post);
size_t posting_alerts_needs(const posting_alerts_state *state);
const posting_alert_record *posting_alerts_next_need(const posting_alerts_state *state,
                                                     const posting_alerts_need_cursor *cursor,
                                                     posting_alerts_need_cursor *next);
bool posting_alerts_switched_off(const posting_alerts_state *state, uint8_t channel);
const posting_alert_record *posting_alerts_missed_of(const posting_alerts_state *state,
                                                     const uint8_t post_id[EDITORIAL_ID_BYTES]);
const posting_alert_record *posting_alerts_lost_of(const posting_alerts_state *state,
                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_alerts_has_post(const posting_alert_record *record);
void posting_alerts_put_reason(posting_view_buf *buf, const posting_alert_record *record);
void posting_alerts_put_week(posting_view_buf *buf, const posting_alert_record *record);
void posting_alerts_put_times(posting_view_buf *buf, const posting_alert_record *record);
void posting_alerts_put_action(posting_view_buf *buf, const posting_alert_record *record);

#endif
