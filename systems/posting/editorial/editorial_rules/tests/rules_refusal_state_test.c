#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_state_box {
    uint64_t lead;
    rules_state value;
    unsigned char tail[16];
} rules_refusal_state_box;

static rules_refusal_state_box rules_refusal_state_slot;
static rules_refusal_state_box rules_refusal_state_snapshot;
static const unsigned char rules_refusal_state_tail[16] = "rules-state-tail";
static const uint8_t rules_refusal_state_zero_id[RULES_ID_BYTES] = {0};

static void rules_refusal_state_begin(void) {
    memset(&rules_refusal_state_slot, 0xA5, sizeof rules_refusal_state_slot);
    rules_refusal_state_slot.lead = 0x1010202030304040ULL;
    memcpy(rules_refusal_state_slot.tail, rules_refusal_state_tail, sizeof rules_refusal_state_slot.tail);
}

static void rules_refusal_state_mark(void) {
    memcpy(&rules_refusal_state_snapshot, &rules_refusal_state_slot, sizeof rules_refusal_state_slot);
}

static void rules_refusal_state_guard(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_state_slot.lead, 0x1010202030304040ULL);
    CHECK_EQ_MEM(test, rules_refusal_state_slot.tail, sizeof rules_refusal_state_slot.tail,
                 rules_refusal_state_tail, sizeof rules_refusal_state_tail);
    CHECK_EQ_I64(test, memcmp(&rules_refusal_state_slot, &rules_refusal_state_snapshot,
                              sizeof rules_refusal_state_slot), 0);
}

static void rules_refusal_state_seed_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_state_slot.value, &zone), RULES_OK);
}

static void t_refuse_apply_zone_null_state(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_zone(NULL, &zone), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_zone_null_zone(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_state_slot.value, NULL), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_zone_bad_rule(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_state_slot.value, &zone), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_null_state(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(NULL, &cadence), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_null_cadence(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_state_slot.value, NULL), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_bad_pref_hour(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .pref_hour = 24};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_state_slot.value, &cadence), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_bad_pref_minute(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .pref_minute = 60};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_state_slot.value, &cadence), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_bad_quiet_weekdays(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .quiet_weekdays = 128};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_state_slot.value, &cadence), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_bad_forbid_prices(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .forbid_prices = 2};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_state_slot.value, &cadence), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_cadence_bad_order_rank(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .order_rank = 17};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_cadence(&rules_refusal_state_slot.value, &cadence), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_quiet_add_null_state(ctest_t *test) {
    rules_quiet_date_set date = {.local_day = 1};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(NULL, &date), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_quiet_add_null_date(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&rules_refusal_state_slot.value, NULL), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_quiet_add_bad_date(ctest_t *test) {
    rules_quiet_date_set date = {.local_day = -1};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&rules_refusal_state_slot.value, &date), RULES_REFUSE_BAD_DATE);
    rules_refusal_state_guard(test);
    date.local_day = 84006;
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&rules_refusal_state_slot.value, &date), RULES_REFUSE_BAD_DATE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_quiet_remove_null_state(ctest_t *test) {
    rules_quiet_date_set date = {.local_day = 1};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_quiet_date_remove(NULL, &date), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_quiet_remove_null_date(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_quiet_date_remove(&rules_refusal_state_slot.value, NULL), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_set_null_state(ctest_t *test) {
    rules_slot_set slot = {.channel = 1};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_set(NULL, &slot), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_set_null_slot(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_state_slot.value, NULL), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_set_no_zone(ctest_t *test) {
    rules_slot_set slot = {.channel = 1};
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_state_slot.value, &slot), RULES_REFUSE_NO_ZONE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_set_invalid_zone(ctest_t *test) {
    rules_slot_set slot = {.channel = 1};
    rules_zone_set bad_zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    rules_refusal_state_begin();
    rules_refusal_state_slot.value.zone = bad_zone;
    rules_refusal_state_slot.value.zone_set = 1;
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_state_slot.value, &slot), RULES_REFUSE_NO_ZONE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_set_bad_channel(ctest_t *test) {
    rules_slot_set slot = {.channel = 0};
    rules_refusal_state_begin();
    rules_refusal_state_seed_zone(test);
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_state_slot.value, &slot), RULES_REFUSE_BAD_CHANNEL);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_set_bad_rule(ctest_t *test) {
    rules_slot_set slot = {.channel = 1};
    rules_refusal_state_begin();
    rules_refusal_state_seed_zone(test);
    slot.reserved[0] = 1;
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_set(&rules_refusal_state_slot.value, &slot), RULES_REFUSE_BAD_RULE);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_remove_null_state(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_remove(NULL, rules_refusal_state_zero_id, 1),
                 RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_remove_null_event_id(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_remove(&rules_refusal_state_slot.value, NULL, 1),
                 RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_remove_bad_channel(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_remove(&rules_refusal_state_slot.value,
                                              rules_refusal_state_zero_id, 0),
                 RULES_REFUSE_BAD_CHANNEL);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_slot_remove_not_found(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_slot_remove(&rules_refusal_state_slot.value,
                                              rules_refusal_state_zero_id, 1),
                 RULES_REFUSE_NOT_FOUND);
    rules_refusal_state_guard(test);
}

static void t_refuse_apply_week_batch_null_state(ctest_t *test) {
    rules_refusal_state_begin();
    rules_refusal_state_mark();
    CHECK_EQ_U64(test, rules_apply_week_batch(NULL, 1, 1), RULES_REFUSE_BAD_INPUT);
    rules_refusal_state_guard(test);
}

CTEST_SUITE("rules_refusal_state",
            {"refuse_apply_zone_null_state", t_refuse_apply_zone_null_state},
            {"refuse_apply_zone_null_zone", t_refuse_apply_zone_null_zone},
            {"refuse_apply_zone_bad_rule", t_refuse_apply_zone_bad_rule},
            {"refuse_apply_cadence_null_state", t_refuse_apply_cadence_null_state},
            {"refuse_apply_cadence_null_cadence", t_refuse_apply_cadence_null_cadence},
            {"refuse_apply_cadence_bad_pref_hour", t_refuse_apply_cadence_bad_pref_hour},
            {"refuse_apply_cadence_bad_pref_minute", t_refuse_apply_cadence_bad_pref_minute},
            {"refuse_apply_cadence_bad_quiet_weekdays", t_refuse_apply_cadence_bad_quiet_weekdays},
            {"refuse_apply_cadence_bad_forbid_prices", t_refuse_apply_cadence_bad_forbid_prices},
            {"refuse_apply_cadence_bad_order_rank", t_refuse_apply_cadence_bad_order_rank},
            {"refuse_apply_quiet_add_null_state", t_refuse_apply_quiet_add_null_state},
            {"refuse_apply_quiet_add_null_date", t_refuse_apply_quiet_add_null_date},
            {"refuse_apply_quiet_add_bad_date", t_refuse_apply_quiet_add_bad_date},
            {"refuse_apply_quiet_remove_null_state", t_refuse_apply_quiet_remove_null_state},
            {"refuse_apply_quiet_remove_null_date", t_refuse_apply_quiet_remove_null_date},
            {"refuse_apply_slot_set_null_state", t_refuse_apply_slot_set_null_state},
            {"refuse_apply_slot_set_null_slot", t_refuse_apply_slot_set_null_slot},
            {"refuse_apply_slot_set_no_zone", t_refuse_apply_slot_set_no_zone},
            {"refuse_apply_slot_set_invalid_zone", t_refuse_apply_slot_set_invalid_zone},
            {"refuse_apply_slot_set_bad_channel", t_refuse_apply_slot_set_bad_channel},
            {"refuse_apply_slot_set_bad_rule", t_refuse_apply_slot_set_bad_rule},
            {"refuse_apply_slot_remove_null_state", t_refuse_apply_slot_remove_null_state},
            {"refuse_apply_slot_remove_null_event_id", t_refuse_apply_slot_remove_null_event_id},
            {"refuse_apply_slot_remove_bad_channel", t_refuse_apply_slot_remove_bad_channel},
            {"refuse_apply_slot_remove_not_found", t_refuse_apply_slot_remove_not_found},
            {"refuse_apply_week_batch_null_state", t_refuse_apply_week_batch_null_state})
