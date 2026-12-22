#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_fold_state_box {
    uint64_t lead;
    rules_state value;
    unsigned char tail[16];
} rules_refusal_fold_state_box;

static rules_refusal_fold_state_box rules_refusal_fold_state_slot;
static rules_refusal_fold_state_box rules_refusal_fold_state_snapshot;
static const unsigned char rules_refusal_fold_state_tail[16] = "rules-fold-guard";
static const uint8_t rules_refusal_fold_zeroes[64] = {0};

static void rules_refusal_fold_begin(void) {
    memset(&rules_refusal_fold_state_slot, 0xA5, sizeof rules_refusal_fold_state_slot);
    rules_refusal_fold_state_slot.lead = 0x4040505060607070ULL;
    memcpy(rules_refusal_fold_state_slot.tail, rules_refusal_fold_state_tail,
           sizeof rules_refusal_fold_state_slot.tail);
    rules_state_init(&rules_refusal_fold_state_slot.value);
}

static void rules_refusal_fold_mark(void) {
    memcpy(&rules_refusal_fold_state_snapshot, &rules_refusal_fold_state_slot,
           sizeof rules_refusal_fold_state_slot);
}

static void rules_refusal_fold_guard(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_fold_state_slot.lead, 0x4040505060607070ULL);
    CHECK_EQ_MEM(test, rules_refusal_fold_state_slot.tail, sizeof rules_refusal_fold_state_slot.tail,
                 rules_refusal_fold_state_tail, sizeof rules_refusal_fold_state_tail);
    CHECK_EQ_I64(test, memcmp(&rules_refusal_fold_state_slot, &rules_refusal_fold_state_snapshot,
                              sizeof rules_refusal_fold_state_slot), 0);
}

static void t_refuse_fold_null_state(ctest_t *test) {
    editorial_rule_quiet_date item = {.local_day = 20000};
    ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = EDITORIAL_RULE_QUIET_DATE_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(NULL, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_null_head(ctest_t *test) {
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, NULL, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_null_payload_with_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_ZONE_SET, .len = EDITORIAL_RULE_ZONE_SET_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, NULL));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_unknown_kind(ctest_t *test) {
    ev_head head = {.kind = EV_NO_KIND, .len = 0};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, NULL));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_zone_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_ZONE_SET, .len = 15};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_cadence_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_CADENCE_SET, .len = 15};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_week_batch_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .len = 7};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_quiet_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = 3};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_term_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_TERM_ADDED, .len = 7};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_slot_set_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_SET, .len = 31};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_refuse_fold_slot_removed_wrong_length(ctest_t *test) {
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_REMOVED, .len = 23};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, !rules_fold(&rules_refusal_fold_state_slot.value, &head, rules_refusal_fold_zeroes));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_zone_reserved_bytes_without_change(ctest_t *test) {
    editorial_rule_zone_set item = {.std_offset_s = 0, .dst_offset_s = 0};
    ev_head head = {.kind = EDITORIAL_RULE_ZONE_SET, .len = EDITORIAL_RULE_ZONE_SET_BYTES};
    item.reserved[0] = 1;
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_zone_bad_rule_without_change(ctest_t *test) {
    editorial_rule_zone_set item = {.std_offset_s = 0, .dst_offset_s = 3600};
    ev_head head = {.kind = EDITORIAL_RULE_ZONE_SET, .len = EDITORIAL_RULE_ZONE_SET_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_cadence_bad_channel_without_change(ctest_t *test) {
    editorial_rule_cadence_set item = {.max_per_day = 1, .channel = 0};
    ev_head head = {.kind = EDITORIAL_RULE_CADENCE_SET, .len = EDITORIAL_RULE_CADENCE_SET_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_cadence_bad_rule_without_change(ctest_t *test) {
    editorial_rule_cadence_set item = {.max_per_day = 1, .channel = 1, .pref_hour = 24};
    ev_head head = {.kind = EDITORIAL_RULE_CADENCE_SET, .len = EDITORIAL_RULE_CADENCE_SET_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_quiet_bad_date_without_change(ctest_t *test) {
    editorial_rule_quiet_date item = {.local_day = 84006};
    ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = EDITORIAL_RULE_QUIET_DATE_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_quiet_duplicate_without_change(ctest_t *test) {
    editorial_rule_quiet_date item = {.local_day = 20000};
    rules_quiet_date_set setup = {.local_day = 20000};
    ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = EDITORIAL_RULE_QUIET_DATE_BYTES};
    rules_refusal_fold_begin();
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&rules_refusal_fold_state_slot.value, &setup), RULES_OK);
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

static void t_fold_accepts_quiet_remove_missing_without_change(ctest_t *test) {
    editorial_rule_quiet_date item = {.local_day = 20000};
    ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_REMOVED, .len = EDITORIAL_RULE_QUIET_DATE_BYTES};
    rules_refusal_fold_begin();
    rules_refusal_fold_mark();
    CHECK(test, rules_fold(&rules_refusal_fold_state_slot.value, &head, &item));
    rules_refusal_fold_guard(test);
}

CTEST_SUITE("rules_refusal_fold",
            {"refuse_fold_null_state", t_refuse_fold_null_state},
            {"refuse_fold_null_head", t_refuse_fold_null_head},
            {"refuse_fold_null_payload_with_length", t_refuse_fold_null_payload_with_length},
            {"refuse_fold_unknown_kind", t_refuse_fold_unknown_kind},
            {"refuse_fold_zone_wrong_length", t_refuse_fold_zone_wrong_length},
            {"refuse_fold_cadence_wrong_length", t_refuse_fold_cadence_wrong_length},
            {"refuse_fold_week_batch_wrong_length", t_refuse_fold_week_batch_wrong_length},
            {"refuse_fold_quiet_wrong_length", t_refuse_fold_quiet_wrong_length},
            {"refuse_fold_term_wrong_length", t_refuse_fold_term_wrong_length},
            {"refuse_fold_slot_set_wrong_length", t_refuse_fold_slot_set_wrong_length},
            {"refuse_fold_slot_removed_wrong_length", t_refuse_fold_slot_removed_wrong_length},
            {"fold_accepts_zone_reserved_bytes_without_change",
             t_fold_accepts_zone_reserved_bytes_without_change},
            {"fold_accepts_zone_bad_rule_without_change", t_fold_accepts_zone_bad_rule_without_change},
            {"fold_accepts_cadence_bad_channel_without_change",
             t_fold_accepts_cadence_bad_channel_without_change},
            {"fold_accepts_cadence_bad_rule_without_change",
             t_fold_accepts_cadence_bad_rule_without_change},
            {"fold_accepts_quiet_bad_date_without_change",
             t_fold_accepts_quiet_bad_date_without_change},
            {"fold_accepts_quiet_duplicate_without_change",
             t_fold_accepts_quiet_duplicate_without_change},
            {"fold_accepts_quiet_remove_missing_without_change",
             t_fold_accepts_quiet_remove_missing_without_change})
