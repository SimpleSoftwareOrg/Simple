#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_schedule_answer_box {
    uint64_t lead;
    rules_schedule_answer value;
    unsigned char tail[16];
} rules_refusal_schedule_answer_box;

static rules_refusal_schedule_answer_box rules_refusal_schedule_answer_slot;
static rules_state rules_refusal_schedule_state;
static const unsigned char rules_refusal_schedule_tail[16] = "rules-sched-tail";

static void rules_refusal_schedule_answer_begin(void) {
    memset(&rules_refusal_schedule_answer_slot, 0xA5, sizeof rules_refusal_schedule_answer_slot);
    rules_refusal_schedule_answer_slot.lead = 0x80809090A0A0B0B0ULL;
    memcpy(rules_refusal_schedule_answer_slot.tail, rules_refusal_schedule_tail,
           sizeof rules_refusal_schedule_answer_slot.tail);
}

static void rules_refusal_schedule_answer_edges(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_schedule_answer_slot.lead, 0x80809090A0A0B0B0ULL);
    CHECK_EQ_MEM(test, rules_refusal_schedule_answer_slot.tail, sizeof rules_refusal_schedule_answer_slot.tail,
                 rules_refusal_schedule_tail, sizeof rules_refusal_schedule_tail);
}

static void rules_refusal_schedule_expect(ctest_t *test, uint64_t reason) {
    CHECK_EQ_U64(test, rules_refusal_schedule_answer_slot.value.allowed, 0);
    CHECK_EQ_U64(test, rules_refusal_schedule_answer_slot.value.reason, reason);
    CHECK_EQ_I64(test, rules_refusal_schedule_answer_slot.value.due_utc, 0);
    CHECK_EQ_I64(test, rules_refusal_schedule_answer_slot.value.local_day, 0);
    CHECK_EQ_U64(test, rules_refusal_schedule_answer_slot.value.time_kind, 0);
    rules_refusal_schedule_answer_edges(test);
}

static int64_t rules_refusal_schedule_day_utc(int32_t year, uint8_t month, uint8_t day) {
    int32_t local_day = 0;
    bool valid = rules_day_from_ymd(year, month, day, &local_day);
    return valid ? (int64_t)local_day * 86400 : 0;
}

static int64_t rules_refusal_schedule_clock(uint8_t hour, uint8_t minute) {
    return (int64_t)hour * 3600 + (int64_t)minute * 60;
}

static void rules_refusal_schedule_make_id(uint8_t out[RULES_ID_BYTES], uint8_t tag) {
    memset(out, 0, RULES_ID_BYTES);
    out[0] = tag;
}

static void rules_refusal_schedule_seed_base(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set cadence = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &cadence), RULES_OK);
}

static void t_refuse_schedule_null_state(ctest_t *test) {
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 10),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 1), .channel = 1};
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(NULL, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_BAD_INPUT);
}

static void t_refuse_schedule_null_request(ctest_t *test) {
    rules_refusal_schedule_seed_base(test);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, NULL, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_BAD_INPUT);
}

static void t_refuse_schedule_invalid_zone(ctest_t *test) {
    rules_zone_set bad_zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 10),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 1), .channel = 1};
    rules_state_init(&rules_refusal_schedule_state);
    rules_refusal_schedule_state.zone = bad_zone;
    rules_refusal_schedule_state.zone_set = 1;
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_NO_ZONE);
}

static void t_refuse_schedule_bad_rule_reserved(ctest_t *test) {
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 10),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 1), .channel = 1};
    rules_refusal_schedule_seed_base(test);
    request.reserved[0] = 1;
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_BAD_RULE);
}

static void t_refuse_schedule_approved_after_event(ctest_t *test) {
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 10),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 11), .channel = 1};
    rules_refusal_schedule_seed_base(test);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_TOO_LATE);
}

static void t_refuse_schedule_outside_supported_day(ctest_t *test) {
    int64_t beyond_utc = 84006;
    rules_post_req request = {.channel = 1};
    beyond_utc *= 86400;
    request.event_start_utc = beyond_utc;
    request.approved_utc = beyond_utc;
    rules_refusal_schedule_seed_base(test);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_TOO_LATE);
}

static void t_refuse_schedule_due_before_approved(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set cadence = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12,
                                 .pref_minute = 30};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 8) +
                                                      rules_refusal_schedule_clock(18, 0),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 8) +
                                                 rules_refusal_schedule_clock(13, 0),
                              .channel = 1};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &cadence), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_TOO_LATE);
}

static void t_refuse_schedule_order_past_event(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set first = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12, .order_rank = 1};
    rules_cadence_set second = {.lead_s = 0, .min_gap_s = 7200, .max_per_day = 2, .channel = 2,
                                .pref_hour = 12, .order_rank = 2};
    rules_slot_set prior = {.due_utc = rules_refusal_schedule_day_utc(2026, 6, 8) +
                                       rules_refusal_schedule_clock(17, 0),
                            .channel = 1};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 8) +
                                                      rules_refusal_schedule_clock(18, 0),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 8), .channel = 2};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &first), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &second), RULES_OK);
    rules_refusal_schedule_make_id(prior.event_id, 7);
    rules_refusal_schedule_make_id(request.event_id, 7);
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_schedule_state, &prior), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_TOO_LATE);
}

static void t_refuse_schedule_local_day_regresses(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 64800,
                           .dst_start = {.month = 3, .hour_utc = 1},
                           .dst_end = {.month = 10, .hour_utc = 23}};
    rules_cadence_set cadence = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12};
    int64_t switch_utc = rules_refusal_schedule_day_utc(2026, 10, 25) +
                         rules_refusal_schedule_clock(23, 0);
    rules_post_req request = {.event_start_utc = switch_utc, .approved_utc = switch_utc - 1,
                              .channel = 1};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &cadence), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_TOO_LATE);
}

static void t_refuse_schedule_quiet_weekday(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set cadence = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12,
                                 .quiet_weekdays = 127};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 8) +
                                                      rules_refusal_schedule_clock(18, 0),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 8), .channel = 1};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &cadence), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_QUIET_DAY);
}

static void t_refuse_schedule_zero_max_per_day(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set cadence = {.lead_s = 0, .max_per_day = 0, .channel = 1, .pref_hour = 12};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 8) +
                                                      rules_refusal_schedule_clock(18, 0),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 8), .channel = 1};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &cadence), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_CADENCE_LIMIT);
}

static void t_refuse_schedule_shifted_day_quiet(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set first = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12, .order_rank = 1};
    rules_cadence_set second = {.lead_s = 259200, .min_gap_s = 3600, .max_per_day = 2, .channel = 2,
                                .pref_hour = 12, .order_rank = 2};
    rules_quiet_date_set quiet = {.local_day = 0};
    rules_slot_set prior = {.due_utc = rules_refusal_schedule_day_utc(2026, 6, 10) +
                                       rules_refusal_schedule_clock(12, 0),
                            .channel = 1};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 12) +
                                                      rules_refusal_schedule_clock(18, 0),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 8), .channel = 2};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &first), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &second), RULES_OK);
    CHECK(test, rules_day_from_ymd(2026, 6, 10, &quiet.local_day));
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&rules_refusal_schedule_state, &quiet), RULES_OK);
    rules_refusal_schedule_make_id(prior.event_id, 1);
    rules_refusal_schedule_make_id(request.event_id, 1);
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_schedule_state, &prior), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_QUIET_DAY);
}

static void t_refuse_schedule_shifted_day_cadence_full(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set first = {.lead_s = 0, .max_per_day = 2, .channel = 1, .pref_hour = 12, .order_rank = 1};
    rules_cadence_set second = {.lead_s = 259200, .min_gap_s = 3600, .max_per_day = 1, .channel = 2,
                                .pref_hour = 12, .order_rank = 2};
    rules_slot_set prior = {.due_utc = rules_refusal_schedule_day_utc(2026, 6, 10) +
                                       rules_refusal_schedule_clock(12, 0),
                            .channel = 1};
    rules_slot_set other = {.due_utc = rules_refusal_schedule_day_utc(2026, 6, 10) +
                                       rules_refusal_schedule_clock(12, 30),
                            .channel = 2};
    rules_post_req request = {.event_start_utc = rules_refusal_schedule_day_utc(2026, 6, 12) +
                                                      rules_refusal_schedule_clock(18, 0),
                              .approved_utc = rules_refusal_schedule_day_utc(2026, 6, 8), .channel = 2};
    rules_state_init(&rules_refusal_schedule_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_schedule_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &first), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_schedule_state, &second), RULES_OK);
    rules_refusal_schedule_make_id(prior.event_id, 1);
    rules_refusal_schedule_make_id(other.event_id, 2);
    rules_refusal_schedule_make_id(request.event_id, 1);
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_schedule_state, &prior), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_schedule_state, &other), RULES_OK);
    rules_refusal_schedule_answer_begin();
    rules_schedule_post(&rules_refusal_schedule_state, &request, &rules_refusal_schedule_answer_slot.value);
    rules_refusal_schedule_expect(test, RULES_REFUSE_CADENCE_LIMIT);
}

CTEST_SUITE("rules_refusal_schedule",
            {"refuse_schedule_null_state", t_refuse_schedule_null_state},
            {"refuse_schedule_null_request", t_refuse_schedule_null_request},
            {"refuse_schedule_invalid_zone", t_refuse_schedule_invalid_zone},
            {"refuse_schedule_bad_rule_reserved", t_refuse_schedule_bad_rule_reserved},
            {"refuse_schedule_approved_after_event", t_refuse_schedule_approved_after_event},
            {"refuse_schedule_outside_supported_day", t_refuse_schedule_outside_supported_day},
            {"refuse_schedule_due_before_approved", t_refuse_schedule_due_before_approved},
            {"refuse_schedule_order_past_event", t_refuse_schedule_order_past_event},
            {"refuse_schedule_local_day_regresses", t_refuse_schedule_local_day_regresses},
            {"refuse_schedule_quiet_weekday", t_refuse_schedule_quiet_weekday},
            {"refuse_schedule_zero_max_per_day", t_refuse_schedule_zero_max_per_day},
            {"refuse_schedule_shifted_day_quiet", t_refuse_schedule_shifted_day_quiet},
            {"refuse_schedule_shifted_day_cadence_full", t_refuse_schedule_shifted_day_cadence_full})
