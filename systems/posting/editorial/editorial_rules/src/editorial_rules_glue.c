#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

static void editorial_rules_rules_thunk_zone_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_zone_set event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_zone_set(state, head, &event);
}

static void editorial_rules_rules_thunk_cadence_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_cadence_set event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_cadence_set(state, head, &event);
}

static void editorial_rules_rules_thunk_add_quiet(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_quiet_date event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_add_quiet(state, head, &event);
}

static void editorial_rules_rules_thunk_del_quiet(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_quiet_date event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_del_quiet(state, head, &event);
}

static void editorial_rules_rules_thunk_term_added(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_term event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    editorial_rules_rules_on_term_added(state, head, &event, tail);
}

static void editorial_rules_rules_thunk_term_removed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_term event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    editorial_rules_rules_on_term_removed(state, head, &event, tail);
}

static void editorial_rules_rules_thunk_slot_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_slot_set event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_slot_set(state, head, &event);
}

static void editorial_rules_rules_thunk_slot_removed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_slot_removed event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_slot_removed(state, head, &event);
}

static void editorial_rules_rules_thunk_week_batch_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_week_batch event;
    memcpy(&event, payload, sizeof event);
    editorial_rules_rules_on_week_batch_set(state, head, &event);
}

static const ev_fold editorial_rules_rules_folds[] = {
    {.kind = EDITORIAL_RULE_ZONE_SET, .least = sizeof(editorial_rule_zone_set),
     .entry = &editorial_rule_zone_set_entry, .fold = editorial_rules_rules_thunk_zone_set},
    {.kind = EDITORIAL_RULE_CADENCE_SET, .least = sizeof(editorial_rule_cadence_set),
     .entry = &editorial_rule_cadence_set_entry, .fold = editorial_rules_rules_thunk_cadence_set},
    {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .least = sizeof(editorial_rule_quiet_date),
     .entry = &editorial_rule_quiet_date_set_entry, .fold = editorial_rules_rules_thunk_add_quiet},
    {.kind = EDITORIAL_RULE_QUIET_DATE_REMOVED, .least = sizeof(editorial_rule_quiet_date),
     .entry = &editorial_rule_quiet_date_removed_entry, .fold = editorial_rules_rules_thunk_del_quiet},
    {.kind = EDITORIAL_RULE_TERM_ADDED, .least = sizeof(editorial_rule_term),
     .entry = &editorial_rule_term_added_entry, .fold = editorial_rules_rules_thunk_term_added},
    {.kind = EDITORIAL_RULE_TERM_REMOVED, .least = sizeof(editorial_rule_term),
     .entry = &editorial_rule_term_removed_entry, .fold = editorial_rules_rules_thunk_term_removed},
    {.kind = EDITORIAL_RULE_SLOT_SET, .least = sizeof(editorial_rule_slot_set),
     .entry = &editorial_rule_slot_set_entry, .fold = editorial_rules_rules_thunk_slot_set},
    {.kind = EDITORIAL_RULE_SLOT_REMOVED, .least = sizeof(editorial_rule_slot_removed),
     .entry = &editorial_rule_slot_removed_entry, .fold = editorial_rules_rules_thunk_slot_removed},
    {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .least = sizeof(editorial_rule_week_batch),
     .entry = &editorial_rule_week_batch_set_entry, .fold = editorial_rules_rules_thunk_week_batch_set},
};

static const ev_selector editorial_rules_selectors[] = {
    {.name = "editorial.rules", .offset = 0, .bytes = sizeof(editorial_rules_state),
     .folds = editorial_rules_rules_folds,
     .fold_count = sizeof editorial_rules_rules_folds / sizeof editorial_rules_rules_folds[0]},
};

const ev_module editorial_rules_module = {
    .name = "editorial.rules",
    .selectors = editorial_rules_selectors,
    .selector_count = sizeof editorial_rules_selectors / sizeof editorial_rules_selectors[0],
    .state_bytes = sizeof(editorial_rules_state),
};
