#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_foldpay_state_box {
    uint64_t lead;
    rules_state value;
    unsigned char tail[16];
} rules_refusal_foldpay_state_box;

static rules_refusal_foldpay_state_box rules_refusal_foldpay_state_slot;
static rules_refusal_foldpay_state_box rules_refusal_foldpay_state_snapshot;
static const unsigned char rules_refusal_foldpay_state_tail[16] = "rules-foldpay-gd";
static const uint8_t rules_refusal_foldpay_word[3] = {'b', 'a', 'd'};

static void rules_refusal_foldpay_begin(void) {
    memset(&rules_refusal_foldpay_state_slot, 0xA5, sizeof rules_refusal_foldpay_state_slot);
    rules_refusal_foldpay_state_slot.lead = 0x5050606070708080ULL;
    memcpy(rules_refusal_foldpay_state_slot.tail, rules_refusal_foldpay_state_tail,
           sizeof rules_refusal_foldpay_state_slot.tail);
    rules_state_init(&rules_refusal_foldpay_state_slot.value);
}

static void rules_refusal_foldpay_seed_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_foldpay_state_slot.value, &zone), RULES_OK);
}

static void rules_refusal_foldpay_mark(void) {
    memcpy(&rules_refusal_foldpay_state_snapshot, &rules_refusal_foldpay_state_slot,
           sizeof rules_refusal_foldpay_state_slot);
}

static void rules_refusal_foldpay_guard(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_foldpay_state_slot.lead, 0x5050606070708080ULL);
    CHECK_EQ_MEM(test, rules_refusal_foldpay_state_slot.tail, sizeof rules_refusal_foldpay_state_slot.tail,
                 rules_refusal_foldpay_state_tail, sizeof rules_refusal_foldpay_state_tail);
    CHECK_EQ_I64(test, memcmp(&rules_refusal_foldpay_state_slot, &rules_refusal_foldpay_state_snapshot,
                              sizeof rules_refusal_foldpay_state_slot), 0);
}

static void rules_refusal_foldpay_term_payload(uint8_t *payload, uint8_t term_bytes, size_t length) {
    editorial_rule_term item = {.term_bytes = term_bytes};
    memcpy(payload, &item, sizeof item);
    if (length > 0) {
        memcpy(payload + sizeof item, rules_refusal_foldpay_word, length);
    }
}

static void t_fold_accepts_term_reserved_bytes_without_change(ctest_t *test) {
    uint8_t payload[16];
    editorial_rule_term item = {.term_bytes = 3};
    ev_head head = {.kind = EDITORIAL_RULE_TERM_ADDED, .len = 11};
    item.reserved[0] = 1;
    memcpy(payload, &item, sizeof item);
    memcpy(payload + sizeof item, rules_refusal_foldpay_word, sizeof rules_refusal_foldpay_word);
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, payload));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_term_zero_bytes_without_change(ctest_t *test) {
    uint8_t payload[16];
    ev_head head = {.kind = EDITORIAL_RULE_TERM_ADDED, .len = 8};
    rules_refusal_foldpay_term_payload(payload, 0, 0);
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, payload));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_term_tail_mismatch_without_change(ctest_t *test) {
    uint8_t payload[16];
    ev_head head = {.kind = EDITORIAL_RULE_TERM_ADDED, .len = 8};
    rules_refusal_foldpay_term_payload(payload, 1, 0);
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, payload));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_term_nul_without_change(ctest_t *test) {
    uint8_t payload[16];
    ev_head head = {.kind = EDITORIAL_RULE_TERM_ADDED, .len = 9};
    editorial_rule_term item = {.term_bytes = 1};
    memcpy(payload, &item, sizeof item);
    payload[sizeof item] = 0;
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, payload));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_term_invalid_utf8_without_change(ctest_t *test) {
    uint8_t payload[16];
    ev_head head = {.kind = EDITORIAL_RULE_TERM_ADDED, .len = 9};
    editorial_rule_term item = {.term_bytes = 1};
    memcpy(payload, &item, sizeof item);
    payload[sizeof item] = 0xFF;
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, payload));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_term_remove_missing_without_change(ctest_t *test) {
    uint8_t payload[16];
    ev_head head = {.kind = EDITORIAL_RULE_TERM_REMOVED, .len = 11};
    rules_refusal_foldpay_term_payload(payload, 3, sizeof rules_refusal_foldpay_word);
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, payload));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_slot_set_reserved_bytes_without_change(ctest_t *test) {
    editorial_rule_slot_set item = {.channel = 1};
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_SET, .len = EDITORIAL_RULE_SLOT_SET_BYTES};
    item.reserved[0] = 1;
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_seed_zone(test);
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_slot_set_no_zone_without_change(ctest_t *test) {
    editorial_rule_slot_set item = {.channel = 1};
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_SET, .len = EDITORIAL_RULE_SLOT_SET_BYTES};
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_slot_set_bad_channel_without_change(ctest_t *test) {
    editorial_rule_slot_set item = {.channel = 0};
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_SET, .len = EDITORIAL_RULE_SLOT_SET_BYTES};
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_seed_zone(test);
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_slot_removed_reserved_bytes_without_change(ctest_t *test) {
    editorial_rule_slot_removed item = {.channel = 1};
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_REMOVED, .len = EDITORIAL_RULE_SLOT_REMOVED_BYTES};
    item.reserved[0] = 1;
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_slot_remove_missing_without_change(ctest_t *test) {
    editorial_rule_slot_removed item = {.channel = 1};
    ev_head head = {.kind = EDITORIAL_RULE_SLOT_REMOVED, .len = EDITORIAL_RULE_SLOT_REMOVED_BYTES};
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_week_batch_reserved_bytes_without_change(ctest_t *test) {
    editorial_rule_week_batch item = {.channel = 1, .enabled = 1};
    ev_head head = {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .len = EDITORIAL_RULE_WEEK_BATCH_BYTES};
    item.reserved[0] = 1;
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_seed_zone(test);
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_week_batch_no_zone_without_change(ctest_t *test) {
    editorial_rule_week_batch item = {.channel = 1, .enabled = 1};
    ev_head head = {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .len = EDITORIAL_RULE_WEEK_BATCH_BYTES};
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

static void t_fold_accepts_week_batch_bad_enabled_without_change(ctest_t *test) {
    editorial_rule_week_batch item = {.channel = 1, .enabled = 2};
    ev_head head = {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .len = EDITORIAL_RULE_WEEK_BATCH_BYTES};
    rules_refusal_foldpay_begin();
    rules_refusal_foldpay_seed_zone(test);
    rules_refusal_foldpay_mark();
    CHECK(test, rules_fold(&rules_refusal_foldpay_state_slot.value, &head, &item));
    rules_refusal_foldpay_guard(test);
}

CTEST_SUITE("rules_refusal_fold_payload",
            {"fold_accepts_term_reserved_bytes_without_change",
             t_fold_accepts_term_reserved_bytes_without_change},
            {"fold_accepts_term_zero_bytes_without_change", t_fold_accepts_term_zero_bytes_without_change},
            {"fold_accepts_term_tail_mismatch_without_change",
             t_fold_accepts_term_tail_mismatch_without_change},
            {"fold_accepts_term_nul_without_change", t_fold_accepts_term_nul_without_change},
            {"fold_accepts_term_invalid_utf8_without_change",
             t_fold_accepts_term_invalid_utf8_without_change},
            {"fold_accepts_term_remove_missing_without_change",
             t_fold_accepts_term_remove_missing_without_change},
            {"fold_accepts_slot_set_reserved_bytes_without_change",
             t_fold_accepts_slot_set_reserved_bytes_without_change},
            {"fold_accepts_slot_set_no_zone_without_change", t_fold_accepts_slot_set_no_zone_without_change},
            {"fold_accepts_slot_set_bad_channel_without_change",
             t_fold_accepts_slot_set_bad_channel_without_change},
            {"fold_accepts_slot_removed_reserved_bytes_without_change",
             t_fold_accepts_slot_removed_reserved_bytes_without_change},
            {"fold_accepts_slot_remove_missing_without_change",
             t_fold_accepts_slot_remove_missing_without_change},
            {"fold_accepts_week_batch_reserved_bytes_without_change",
             t_fold_accepts_week_batch_reserved_bytes_without_change},
            {"fold_accepts_week_batch_no_zone_without_change",
             t_fold_accepts_week_batch_no_zone_without_change},
            {"fold_accepts_week_batch_bad_enabled_without_change",
             t_fold_accepts_week_batch_bad_enabled_without_change})
