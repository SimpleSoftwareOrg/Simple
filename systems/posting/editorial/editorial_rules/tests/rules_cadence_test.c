#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_state state;

static void setup_sofia(ctest_t *test) {
    rules_zone_set zone = {
        .std_offset_s = 7200,
        .dst_offset_s = 10800,
        .dst_start = {.month = 3, .hour_utc = 1},
        .dst_end = {.month = 10, .hour_utc = 1},
    };
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_zone(&state, &zone), RULES_OK);
}

static int64_t day_utc(int32_t year, uint8_t month, uint8_t day) {
    int32_t day_num = 0;
    bool ok_day = rules_day_from_ymd(year, month, day, &day_num);
    return ok_day ? (int64_t)day_num * 86400 : 0;
}

static int64_t clock_s(uint8_t hour, uint8_t minute) {
    return (int64_t)hour * 3600 + (int64_t)minute * 60;
}

static void make_id(uint8_t out[RULES_ID_BYTES], uint8_t tag) {
    memset(out, 0, RULES_ID_BYTES);
    out[0] = tag;
}

static void set_channel(ctest_t *test, const rules_cadence_set *cadence) {
    CHECK_EQ_U64(test, rules_apply_cadence(&state, cadence), RULES_OK);
}

static void t_due_time_uses_lead_and_preferred_local_hour(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .pref_minute = 30};
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 10) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 1) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(req.event_id, 1);
    set_channel(test, &chan);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    CHECK_EQ_U64(test, answer.reason, RULES_OK);
    CHECK_EQ_I64(test, answer.due_utc, day_utc(2026, 6, 8) + clock_s(9, 30));
    CHECK_EQ_U64(test, answer.time_kind, RULES_TIME_UNIQUE);
}

static void t_quiet_weekday_steps_back_to_earlier_free_day(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .pref_minute = 30,
                              .quiet_weekdays = (uint8_t)(1u << 6)};
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 9) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 1) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(req.event_id, 2);
    set_channel(test, &chan);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    CHECK_EQ_I64(test, answer.due_utc, day_utc(2026, 6, 6) + clock_s(9, 30));
}

static void t_quiet_day_without_earlier_free_day_refuses(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .pref_minute = 30};
    rules_quiet_date_set quiet_date;
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 8) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 6) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(req.event_id, 3);
    set_channel(test, &chan);
    CHECK(test, rules_day_from_ymd(2026, 6, 6, &quiet_date.local_day));
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&state, &quiet_date), RULES_OK);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_QUIET_DAY);
    CHECK_EQ_U64(test, rules_post_reject_reason(answer.reason), EDITORIAL_POST_REJECT_QUIET_DAY);
}

static void t_cadence_full_refuses_when_all_days_filled(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 1, .channel = 1, .pref_hour = 12, .pref_minute = 30};
    rules_slot_set slot = {.due_utc = day_utc(2026, 6, 6) + clock_s(8, 0), .channel = 1};
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 8) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 6) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(slot.event_id, 9);
    make_id(req.event_id, 4);
    set_channel(test, &chan);
    CHECK_EQ_U64(test, rules_apply_slot_set(&state, &slot), RULES_OK);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_CADENCE_LIMIT);
    CHECK_EQ_U64(test, rules_post_reject_reason(answer.reason), EDITORIAL_POST_REJECT_CADENCE_LIMIT);
}

static void t_too_late_when_due_would_follow_event_start(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .pref_minute = 30};
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 8) + clock_s(8, 0),
                          .approved_utc = day_utc(2026, 6, 8) + clock_s(7, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(req.event_id, 5);
    set_channel(test, &chan);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_TOO_LATE);
}

static void t_channel_order_enforces_minimum_gap(ctest_t *test) {
    rules_cadence_set first = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .order_rank = 1};
    rules_cadence_set second = {.lead_s = 2 * 86400, .min_gap_s = 7200, .max_per_day = 2, .channel = 2,
                                .pref_hour = 12, .order_rank = 2};
    rules_slot_set prior = {.due_utc = day_utc(2026, 6, 8) + clock_s(9, 0), .channel = 1};
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 10) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 1) + clock_s(6, 0), .channel = 2};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(prior.event_id, 7);
    make_id(req.event_id, 7);
    set_channel(test, &first);
    set_channel(test, &second);
    CHECK_EQ_U64(test, rules_apply_slot_set(&state, &prior), RULES_OK);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    CHECK_EQ_I64(test, answer.due_utc, day_utc(2026, 6, 8) + clock_s(11, 0));
}

static void t_channel_order_refuses_later_channel_conflict(ctest_t *test) {
    rules_cadence_set first = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .order_rank = 1};
    rules_cadence_set second = {.lead_s = 2 * 86400, .min_gap_s = 7200, .max_per_day = 2, .channel = 2,
                                .pref_hour = 12, .order_rank = 2};
    rules_slot_set later = {.due_utc = day_utc(2026, 6, 8) + clock_s(9, 30), .channel = 2};
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 10) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 8) + clock_s(8, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(later.event_id, 8);
    make_id(req.event_id, 8);
    set_channel(test, &first);
    set_channel(test, &second);
    CHECK_EQ_U64(test, rules_apply_slot_set(&state, &later), RULES_OK);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_CHANNEL_ORDER);
}

static void t_schedule_without_zone_or_channel_refuses(ctest_t *test) {
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 10) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 1) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    rules_state_init(&state);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_NO_ZONE);
    setup_sofia(test);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0);
    CHECK_EQ_U64(test, answer.reason, RULES_REFUSE_BAD_CHANNEL);
}

static void t_quiet_date_remove_restores_availability(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 12, .pref_minute = 30};
    rules_quiet_date_set quiet_date;
    rules_post_req req = {.event_start_utc = day_utc(2026, 6, 8) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 6, 6) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(req.event_id, 10);
    set_channel(test, &chan);
    CHECK(test, rules_day_from_ymd(2026, 6, 6, &quiet_date.local_day));
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&state, &quiet_date), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&state, &quiet_date), RULES_REFUSE_DUPLICATE);
    CHECK_EQ_U64(test, rules_apply_quiet_date_remove(&state, &quiet_date), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_quiet_date_remove(&state, &quiet_date), RULES_REFUSE_NOT_FOUND);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
}

static void t_schedule_reports_nonexistent_preferred_hour(ctest_t *test) {
    rules_cadence_set chan = {.lead_s = 2 * 86400, .max_per_day = 2, .channel = 1, .pref_hour = 3, .pref_minute = 30};
    rules_post_req req = {.event_start_utc = day_utc(2026, 3, 31) + clock_s(17, 0),
                          .approved_utc = day_utc(2026, 3, 25) + clock_s(6, 0), .channel = 1};
    rules_schedule_answer answer;
    setup_sofia(test);
    make_id(req.event_id, 11);
    set_channel(test, &chan);
    rules_schedule_post(&state, &req, &answer);
    CHECK_EQ_U64(test, answer.allowed, 1);
    CHECK_EQ_U64(test, answer.time_kind, RULES_TIME_NONEXISTENT);
    CHECK_EQ_I64(test, answer.due_utc, day_utc(2026, 3, 29) + clock_s(1, 30));
}

CTEST_SUITE("rules_cadence",
            {"due_time_uses_lead_and_preferred_local_hour", t_due_time_uses_lead_and_preferred_local_hour},
            {"quiet_weekday_steps_back_to_earlier_free_day", t_quiet_weekday_steps_back_to_earlier_free_day},
            {"quiet_day_without_earlier_free_day_refuses", t_quiet_day_without_earlier_free_day_refuses},
            {"cadence_full_refuses_when_all_days_filled", t_cadence_full_refuses_when_all_days_filled},
            {"too_late_when_due_would_follow_event_start", t_too_late_when_due_would_follow_event_start},
            {"channel_order_enforces_minimum_gap", t_channel_order_enforces_minimum_gap},
            {"channel_order_refuses_later_channel_conflict", t_channel_order_refuses_later_channel_conflict},
            {"schedule_without_zone_or_channel_refuses", t_schedule_without_zone_or_channel_refuses},
            {"quiet_date_remove_restores_availability", t_quiet_date_remove_restores_availability},
            {"schedule_reports_nonexistent_preferred_hour", t_schedule_reports_nonexistent_preferred_hour})
