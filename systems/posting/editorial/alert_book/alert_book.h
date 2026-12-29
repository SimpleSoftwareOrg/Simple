#ifndef SYSTEMS_POSTING_EDITORIAL_ALERT_BOOK_ALERT_BOOK_H
#define SYSTEMS_POSTING_EDITORIAL_ALERT_BOOK_ALERT_BOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/week_watch/week_watch.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_plans/posting_plans.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_keys/posting_keys_store.h"
#include "systems/posting/shared/posting_stops/posting_stops.h"

enum {
    POSTING_ALERTS_CAP = 512,
    POSTING_ALERTS_LINKS = 1024,
    POSTING_ALERTS_KEYS = 3,
    POSTING_ALERTS_KEY_BYTES = 16,
    POSTING_ALERTS_RECORD_BYTES = 88,
    POSTING_ALERTS_LINK_BYTES = 56,
    POSTING_ALERTS_STATE_BYTES = 551000
};

typedef enum posting_alerts_key_state {
    POSTING_ALERTS_KEY_UNKNOWN = 0,
    POSTING_ALERTS_KEY_THERE = 1,
    POSTING_ALERTS_KEY_MISSING = 2
} posting_alerts_key_state;

typedef struct posting_alerts_key_row {
    int64_t at_utc;
    uint32_t change;
    uint8_t state;
    uint8_t store_held;
    uint8_t reserved[2];
} posting_alerts_key_row;

enum { POSTING_ALERT_FINISHED_S = 604800 };

enum { POSTING_ALERT_NOT_SENT_S = 604800 };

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
    uint8_t sent_from[POSTING_PLANS_MARK_BYTES];
    uint8_t reserved[3];
} posting_alert_link;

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
    posting_stops stops;
    week_watch_state week;
    posting_alerts_key_row keys[POSTING_ALERTS_KEYS];
    posting_keys_told keys_told;
    uint16_t bot_channels;
    uint16_t test_channels;
    uint8_t store_runs;
    uint8_t reserved_end[3];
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
_Static_assert(sizeof(posting_alerts_key_row) == POSTING_ALERTS_KEY_BYTES, "an alert key row is 16 bytes");
_Static_assert(sizeof(posting_alerts_state) == POSTING_ALERTS_STATE_BYTES, "the size of the posting alerts is known");
_Static_assert(offsetof(posting_alert_record, due_utc) == 72, "alert due time is at 72");
_Static_assert(offsetof(posting_alerts_state, site_ids) == 102432, "alert site map is at 102432");

void posting_alerts_init(posting_alerts_state *state);
__attribute__((warn_unused_result)) uint32_t posting_alerts_active(const posting_alerts_state *state);
__attribute__((warn_unused_result)) uint32_t posting_alerts_dropped(const posting_alerts_state *state);
__attribute__((warn_unused_result)) uint32_t posting_alerts_unapplied(const posting_alerts_state *state);
__attribute__((warn_unused_result)) bool posting_alerts_not_sent(const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_alerts_in_line(const posting_alert_record *record, uint8_t channel, int64_t now_utc);
__attribute__((warn_unused_result)) bool posting_alerts_leads_line(const posting_alerts_state *state, const posting_alert_record *record, int64_t now_utc);
__attribute__((warn_unused_result)) uint16_t posting_alerts_site_of(const posting_alerts_state *state, uint8_t channel);
__attribute__((warn_unused_result)) size_t posting_alerts_needs(const posting_alerts_state *state);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_next_need(const posting_alerts_state *state,
                                                                                         const posting_alerts_need_cursor *cursor,
                                                                                         posting_alerts_need_cursor *next);
__attribute__((warn_unused_result)) bool posting_alerts_switched_off(const posting_alerts_state *state, uint8_t channel);
__attribute__((warn_unused_result)) posting_halt_next posting_alerts_stop_next(const posting_alerts_state *state, const posting_alert_record *stop);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_missed_of(const posting_alerts_state *state,
                                                                                         const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_lost_of(const posting_alerts_state *state,
                                                                                       const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_failed_of(const posting_alerts_state *state,
                                                                                         const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_alerts_is_refusal(uint8_t reason);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_refused_of(const posting_alerts_state *state,
                                                                                          const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_after_live(const posting_alerts_state *state,
                                                                                          const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_desk_of(const posting_alerts_state *state,
                                                                                       const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_stop_of(const posting_alerts_state *state, uint8_t channel);
__attribute__((warn_unused_result)) posting_alerts_key_state posting_alerts_key_of(const posting_alerts_state *state, uint32_t number);

#endif
