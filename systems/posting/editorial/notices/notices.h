#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICES_NOTICES_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICES_NOTICES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/notices/notice_words.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"

enum {
    NOTICES_GATHER_S = 120,
    NOTICES_GAP_S = 900,
    NOTICES_PER_DAY_MAX = 8,
    NOTICES_TRIES_MAX = 8,
    NOTICES_RETRY_S = 3600,
    NOTICES_FLIGHT_S = 900,
    NOTICES_AGAIN_S = 21600,
    NOTICES_SOON_S = 21600,
    NOTICES_DAILY_GAP_S = 43200,
    NOTICES_DAILY_DEFAULT_MIN = 600,
    NOTICES_QUIET_FROM_DEFAULT_MIN = 1380,
    NOTICES_QUIET_TO_DEFAULT_MIN = 540
};

typedef enum notices_class {
    NOTICES_CLASS_NEVER = 0,
    NOTICES_CLASS_DAILY = 1,
    NOTICES_CLASS_AT_ONCE = 2
} notices_class;

enum { NOTICES_STAYS_OFF = 0, NOTICES_WAITS_FOR_KEY = 1, NOTICES_COMES_NOW = 2 };

enum { NOTICES_KEY_IS_LACKING = 1, NOTICES_STORE_RUNS = 2 };

typedef struct notices_state {
    editorial_notices_set settings;
    editorial_notices_row told[EDITORIAL_NOTICES_ROWS_MAX];
    int64_t last_us;
    int64_t last_daily_us;
    int64_t before_daily_us;
    int64_t hold_us;
    int64_t new_chat_id;
    int32_t before_daily_day;
    int32_t last_day;
    int32_t last_daily_day;
    uint32_t number;
    uint32_t told_count;
    uint32_t wake_s;
    uint32_t unapplied;
    uint32_t switched_on_at;
    uint16_t last_alerts;
    uint16_t last_status;
    uint16_t unsure;
    uint16_t before_unsure;
    uint8_t today;
    uint8_t has_settings;
    uint8_t is_waiting;
    uint8_t last_is_daily;
    uint8_t last_result;
    uint8_t last_why;
    uint8_t tries;
    uint8_t is_started;
    uint8_t last_is_first;
    uint8_t stop_why;
    uint8_t comes_back;
    uint8_t key_facts;
    uint32_t key_version;
} notices_state;

_Static_assert(sizeof(notices_state) <= 20600, "the notices keep their book small");

typedef struct notices_facts {
    posting_view_facts words;
    const posting_ask_access *access;
    const notices_state *state;
    int64_t now_us;
} notices_facts;

typedef struct notices_moment {
    int32_t local_day;
    uint32_t minute;
    uint32_t second;
    uint8_t is_known;
    uint8_t is_quiet;
    uint8_t reserved[2];
} notices_moment;

typedef struct notices_plan {
    uint32_t wait_s;
    uint8_t is_due;
    uint8_t is_daily;
    uint8_t is_first;
    uint8_t reserved[1];
} notices_plan;

typedef struct notices_scratch {
    notice_words_list list;
    notice_words_room room;
    posting_approve_ask approve_ask;
    editorial_notices_row rows[EDITORIAL_NOTICES_ROWS_MAX];
    char text[EDITORIAL_NOTICE_TEXT_MAX];
} notices_scratch;

extern const ev_module notices_module;
void notices_init(notices_state *state);
void notices_state_on_notices_set(notices_state *state, const ev_head *head, const editorial_notices_set *event);
void notices_state_on_notice_wanted(notices_state *state, const ev_head *head, const editorial_notice_wanted *event);
void notices_state_on_notices_told(notices_state *state, const ev_head *head, const editorial_notices_told *event,
                                   ev_bytes tail);
void notices_state_on_notice_ended(notices_state *state, const ev_head *head, const channels_notice_ended *event);
void notices_state_on_started(notices_state *state, const ev_head *head, const ev_started *event);
void notices_state_on_store_seen(notices_state *state, const ev_head *head, const channels_store_seen *event);
__attribute__((warn_unused_result)) bool notices_goes_on_alone(const notices_state *state);
__attribute__((warn_unused_result)) bool notices_uses_its_key(const notices_state *state);
__attribute__((warn_unused_result)) bool notices_in_flight(const notices_state *state, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t notices_unsure(const notices_state *state, int64_t now_us);
__attribute__((warn_unused_result)) editorial_notices_set notices_settings(const notices_state *state);
enum { NOTICES_FIRST_BYTES = 96 };

__attribute__((warn_unused_result)) const char *notices_first_text(void);
__attribute__((warn_unused_result)) bool notices_is_quiet(const editorial_notices_set *settings, uint32_t minute);
__attribute__((warn_unused_result)) bool notices_times_valid(const editorial_notices_set *settings);

__attribute__((warn_unused_result)) bool notices_ready(const notices_facts *facts);
__attribute__((warn_unused_result)) notices_moment notices_now(const notices_facts *facts);
__attribute__((warn_unused_result)) uint32_t notices_until(const notices_moment *now, uint32_t minute);
__attribute__((warn_unused_result)) notices_class notices_class_of(const notices_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool notices_is_shown(const notices_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool notices_is_told(const notices_state *state, const posting_alert_record *record);
void notices_pick(const notices_facts *facts, notices_class least, notice_words_list *list);
__attribute__((warn_unused_result)) notices_plan notices_plan_of(const notices_facts *facts);
__attribute__((warn_unused_result)) uint32_t notices_rows(const notices_facts *facts, const notice_words_list *list, editorial_notices_row *rows);

#endif
