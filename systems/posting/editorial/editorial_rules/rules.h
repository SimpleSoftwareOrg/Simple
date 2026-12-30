#ifndef SYSTEMS_POSTING_EDITORIAL_RULES_RULES_H
#define SYSTEMS_POSTING_EDITORIAL_RULES_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    RULES_ID_BYTES = 16,
    RULES_SETUP_SUM_BYTES = 4,
    RULES_CHANNELS_MAX = EDITORIAL_CHANNELS_MAX,
    RULES_QUIET_DATES_MAX = 64,
    RULES_TERMS_MAX = 128,
    RULES_TERM_BYTES_MAX = 64,
    RULES_SCHEDULED_MAX = 256,
    RULES_FIRST_YEAR = 1970,
    RULES_LAST_YEAR = 2199,
    RULES_FIRST_DAY = 0,
    RULES_LAST_DAY = 84005,
    RULES_OFFSET_LIMIT_S = 64800,
    RULES_WEEKDAYS_MASK = 127,
    RULES_WEEKDAYS = 7,
    RULES_DAYS_SEARCH_MAX = 366
};

enum {
    RULES_OK = 0,
    RULES_REFUSE_QUIET_DAY = 1,
    RULES_REFUSE_RESTRICTED_TERM = 2,
    RULES_REFUSE_CADENCE_LIMIT = 3,
    RULES_REFUSE_TOO_LATE = 4,
    RULES_REFUSE_PRICE = 5,
    RULES_REFUSE_INVALID_UTF8 = 6,
    RULES_REFUSE_CHANNEL_ORDER = 7,
    RULES_REFUSE_BAD_CHANNEL = 8,
    RULES_REFUSE_NO_ZONE = 9,
    RULES_REFUSE_BAD_RULE = 10,
    RULES_REFUSE_FULL = 11,
    RULES_REFUSE_NOT_FOUND = 12,
    RULES_REFUSE_DUPLICATE = 13,
    RULES_REFUSE_BAD_TERM = 14,
    RULES_REFUSE_BAD_DATE = 15,
    RULES_REFUSE_TERM_TOO_LONG = 16,
    RULES_REFUSE_BAD_INPUT = 17
};

enum {
    RULES_TIME_UNIQUE = 0,
    RULES_TIME_NONEXISTENT = 1,
    RULES_TIME_AMBIGUOUS = 2,
    RULES_TIME_INVALID = 3
};

typedef struct rules_dst_switch {
    uint8_t month;
    uint8_t hour_utc;
    uint8_t reserved[2];
} rules_dst_switch;

typedef struct rules_zone_set {
    int32_t std_offset_s;
    int32_t dst_offset_s;
    rules_dst_switch dst_start;
    rules_dst_switch dst_end;
} rules_zone_set;

typedef struct rules_cadence_set {
    uint32_t lead_s;
    uint32_t min_gap_s;
    uint16_t max_per_day;
    uint8_t channel;
    uint8_t pref_hour;
    uint8_t pref_minute;
    uint8_t quiet_weekdays;
    uint8_t forbid_prices;
    uint8_t order_rank;
} rules_cadence_set;

typedef struct rules_quiet_date_set {
    int32_t local_day;
} rules_quiet_date_set;

typedef struct rules_term_entry {
    uint8_t bytes[RULES_TERM_BYTES_MAX];
    uint8_t length;
    uint8_t used;
    uint8_t reserved[2];
} rules_term_entry;

typedef struct rules_slot_set {
    uint8_t event_id[RULES_ID_BYTES];
    int64_t due_utc;
    uint8_t channel;
    uint8_t reserved[7];
} rules_slot_set;

typedef struct rules_slot_record {
    uint8_t event_id[RULES_ID_BYTES];
    int64_t due_utc;
    int32_t local_day;
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[2];
} rules_slot_record;

typedef struct rules_state {
    rules_zone_set zone;
    rules_cadence_set channels[RULES_CHANNELS_MAX];
    int32_t quiet_dates[RULES_QUIET_DATES_MAX];
    rules_term_entry terms[RULES_TERMS_MAX];
    rules_slot_record scheduled[RULES_SCHEDULED_MAX];
    uint64_t weekday_quiet_at[RULES_CHANNELS_MAX][RULES_WEEKDAYS];
    uint64_t date_quiet_at[RULES_QUIET_DATES_MAX];
    uint32_t quiet_count;
    uint32_t term_count;
    uint32_t scheduled_count;
    uint8_t week_batch[RULES_CHANNELS_MAX];
    uint8_t zone_set;
    uint8_t reserved[3];
} rules_state;

typedef struct rules_local_time {
    int32_t local_day;
    int32_t offset_s;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t weekday;
    uint8_t is_dst;
    uint8_t reserved[3];
} rules_local_time;

typedef struct rules_utc_match {
    int64_t utc;
    int64_t alt_utc;
    int32_t offset_s;
    uint8_t kind;
    uint8_t reserved[3];
} rules_utc_match;

typedef struct rules_post_req {
    uint8_t event_id[RULES_ID_BYTES];
    int64_t event_start_utc;
    int64_t approved_utc;
    uint8_t channel;
    uint8_t reserved[7];
} rules_post_req;

typedef struct rules_schedule_answer {
    int64_t due_utc;
    int32_t local_day;
    uint8_t allowed;
    uint8_t reason;
    uint8_t time_kind;
    uint8_t reserved;
} rules_schedule_answer;

typedef struct rules_post_text_req {
    const uint8_t *bytes;
    size_t length;
    uint8_t channel;
    uint8_t reserved[7];
} rules_post_text_req;

typedef struct rules_text_answer {
    uint32_t match_offset;
    uint32_t match_len;
    uint8_t allowed;
    uint8_t reason;
    uint8_t term_len;
    uint8_t reserved;
    uint8_t term[RULES_TERM_BYTES_MAX];
} rules_text_answer;

typedef struct rules_setup_ask {
    const uint8_t *event_id;
    uint32_t window_days;
    uint32_t late_limit_s;
    uint8_t channel;
    uint8_t reserved[7];
} rules_setup_ask;

_Static_assert(sizeof(rules_dst_switch) == 4, "rules_dst_switch is 4 bytes");
_Static_assert(sizeof(rules_zone_set) == 16, "rules_zone_set is 16 bytes");
_Static_assert(sizeof(rules_cadence_set) == 16, "rules_cadence_set is 16 bytes");
_Static_assert(sizeof(rules_quiet_date_set) == 4, "rules_quiet_date_set is 4 bytes");
_Static_assert(sizeof(rules_term_entry) == 68, "rules_term_entry is 68 bytes");
_Static_assert(sizeof(rules_slot_set) == 32, "rules_slot_set is 32 bytes");
_Static_assert(sizeof(rules_slot_record) == 32, "rules_slot_record is 32 bytes");
_Static_assert(sizeof(rules_local_time) == 20, "rules_local_time is 20 bytes");
_Static_assert(sizeof(rules_utc_match) == 24, "rules_utc_match is 24 bytes");
_Static_assert(sizeof(rules_post_req) == 40, "rules_post_req is 40 bytes");
_Static_assert(sizeof(rules_schedule_answer) == 16, "rules_schedule_answer is 16 bytes");
_Static_assert(sizeof(rules_text_answer) == 76, "rules_text_answer is 76 bytes");
_Static_assert(sizeof(rules_state) == 18864, "rules_state is 18864 bytes");
_Static_assert(sizeof(rules_state) <= EV_MAX_STATE_BYTES, "rules_state fits EV_MAX_STATE_BYTES");

typedef struct rules_state editorial_rules_state;

extern const ev_module editorial_rules_module;

void rules_state_init(rules_state *state);
__attribute__((warn_unused_result)) bool rules_refuse_text(const void *rules, core_str_t text, uint8_t channel);
__attribute__((warn_unused_result)) bool rules_fold(rules_state *state, const ev_head *head, const void *payload);

__attribute__((warn_unused_result)) uint8_t rules_apply_zone(rules_state *state, const rules_zone_set *zone);
__attribute__((warn_unused_result)) uint8_t rules_apply_cadence(rules_state *state, const rules_cadence_set *cadence);
__attribute__((warn_unused_result)) uint8_t rules_apply_quiet_date_add(rules_state *state, const rules_quiet_date_set *date);
__attribute__((warn_unused_result)) uint8_t rules_apply_quiet_date_remove(rules_state *state, const rules_quiet_date_set *date);
__attribute__((warn_unused_result)) uint8_t rules_apply_term_add(rules_state *state, const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) uint8_t rules_apply_term_remove(rules_state *state, const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) uint8_t rules_apply_slot_set(rules_state *state, const rules_slot_set *slot);
void rules_free_slot(rules_state *state, const uint8_t event_id[RULES_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) uint8_t rules_apply_slot_remove(rules_state *state, const uint8_t event_id[RULES_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) uint8_t rules_apply_week_batch(rules_state *state, uint8_t channel, uint8_t enabled);

__attribute__((warn_unused_result)) bool rules_zone_valid(const rules_zone_set *zone);
__attribute__((warn_unused_result)) bool rules_day_from_ymd(int32_t year, uint8_t month, uint8_t day, int32_t *out_day);
__attribute__((warn_unused_result)) bool rules_ymd_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day);
__attribute__((warn_unused_result)) uint8_t rules_weekday(int32_t local_day);
__attribute__((warn_unused_result)) int32_t rules_offset_s(const rules_zone_set *zone, int64_t utc);
void rules_setup_sum(const rules_state *state, const rules_setup_ask *ask, uint8_t out[RULES_SETUP_SUM_BYTES]);
__attribute__((warn_unused_result)) int32_t rules_local_day(const rules_zone_set *zone, int64_t utc);
__attribute__((warn_unused_result)) bool rules_utc_to_local(const rules_zone_set *zone, int64_t utc, rules_local_time *out);
__attribute__((warn_unused_result)) uint8_t rules_local_to_utc(const rules_zone_set *zone, const rules_local_time *local, rules_utc_match *out);

__attribute__((warn_unused_result)) const rules_cadence_set *rules_channel_of(const rules_state *state, uint8_t channel);
__attribute__((warn_unused_result)) bool rules_quiet_date_has(const rules_state *state, int32_t local_day);
__attribute__((warn_unused_result)) uint64_t rules_quiet_at(const rules_state *state, uint8_t channel, int32_t local_day);
__attribute__((warn_unused_result)) bool rules_week_batch_enabled(const rules_state *state, uint8_t channel);
__attribute__((warn_unused_result)) bool rules_week_day(const rules_state *state, int64_t utc, int32_t *out_week_day);
__attribute__((warn_unused_result)) uint32_t rules_channel_lead_s(const rules_state *state, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t rules_day_post_count(const rules_state *state, uint8_t channel, int32_t local_day);
__attribute__((warn_unused_result)) uint8_t rules_post_reject_reason(uint8_t reason);

void rules_schedule_post(const rules_state *state, const rules_post_req *request, rules_schedule_answer *out);
void rules_check_text(const rules_state *state, const uint8_t *bytes, size_t length, rules_text_answer *out);
void rules_check_prices(const uint8_t *bytes, size_t length, rules_text_answer *out);
void rules_check_post_text(const rules_state *state, const rules_post_text_req *request, rules_text_answer *out);
__attribute__((warn_unused_result)) bool rules_found_in_text(const rules_state *state, const uint8_t *bytes, size_t length,
                                                             const rules_text_answer *found);
__attribute__((warn_unused_result)) uint8_t rules_posting_reason(uint8_t rules_reason);

#endif
