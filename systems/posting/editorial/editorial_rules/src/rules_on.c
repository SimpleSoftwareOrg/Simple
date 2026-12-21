#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

static bool valid_term_event(const editorial_rule_term *event, ev_bytes tail) {
    if (!rules_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->term_bytes == 0 || event->term_bytes > RULES_TERM_BYTES_MAX) return false;
    return tail.len == event->term_bytes && tail.bytes != NULL;
}

void editorial_rules_rules_on_zone_set(void *raw_state, const ev_head *head, const editorial_rule_zone_set *event) {
    rules_zone_set zone;
    (void)head;
    if (raw_state == NULL || event == NULL || !rules_all_zero(event->reserved, sizeof event->reserved)) return;
    memset(&zone, 0, sizeof zone);
    zone.std_offset_s = event->std_offset_s;
    zone.dst_offset_s = event->dst_offset_s;
    zone.dst_start.month = event->dst_start_month;
    zone.dst_start.hour_utc = event->dst_start_hour_utc;
    zone.dst_end.month = event->dst_end_month;
    zone.dst_end.hour_utc = event->dst_end_hour_utc;
    (void)rules_apply_zone(raw_state, &zone);
}

void editorial_rules_rules_on_cadence_set(void *raw_state, const ev_head *head,
                                          const editorial_rule_cadence_set *event) {
    rules_cadence_set cadence;
    (void)head;
    if (raw_state == NULL || event == NULL) return;
    memset(&cadence, 0, sizeof cadence);
    cadence.lead_s = event->lead_s;
    cadence.min_gap_s = event->min_gap_s;
    cadence.max_per_day = event->max_per_day;
    cadence.channel = event->channel;
    cadence.pref_hour = event->pref_hour;
    cadence.pref_minute = event->pref_minute;
    cadence.quiet_weekdays = event->quiet_weekdays;
    cadence.forbid_prices = event->forbid_prices;
    cadence.order_rank = event->order_rank;
    (void)rules_apply_cadence(raw_state, &cadence);
}

void editorial_rules_rules_on_add_quiet(void *raw_state, const ev_head *head, const editorial_rule_quiet_date *event) {
    rules_quiet_date_set date;
    (void)head;
    if (raw_state == NULL || event == NULL) return;
    date.local_day = event->local_day;
    (void)rules_apply_quiet_date_add(raw_state, &date);
}

void editorial_rules_rules_on_del_quiet(void *raw_state, const ev_head *head, const editorial_rule_quiet_date *event) {
    rules_quiet_date_set date;
    (void)head;
    if (raw_state == NULL || event == NULL) return;
    date.local_day = event->local_day;
    (void)rules_apply_quiet_date_remove(raw_state, &date);
}

void editorial_rules_rules_on_term_added(void *raw_state, const ev_head *head, const editorial_rule_term *event,
                                         ev_bytes tail) {
    (void)head;
    if (raw_state == NULL || event == NULL || !valid_term_event(event, tail)) return;
    (void)rules_apply_term_add(raw_state, tail.bytes, event->term_bytes);
}

void editorial_rules_rules_on_term_removed(void *raw_state, const ev_head *head, const editorial_rule_term *event,
                                           ev_bytes tail) {
    (void)head;
    if (raw_state == NULL || event == NULL || !valid_term_event(event, tail)) return;
    (void)rules_apply_term_remove(raw_state, tail.bytes, event->term_bytes);
}

void editorial_rules_rules_on_slot_set(void *raw_state, const ev_head *head, const editorial_rule_slot_set *event) {
    rules_slot_set slot;
    (void)head;
    if (raw_state == NULL || event == NULL || !rules_all_zero(event->reserved, sizeof event->reserved)) return;
    memset(&slot, 0, sizeof slot);
    memcpy(slot.event_id, event->event_id, RULES_ID_BYTES);
    slot.due_utc = event->due_utc;
    slot.channel = event->channel;
    (void)rules_apply_slot_set(raw_state, &slot);
}

void editorial_rules_rules_on_slot_removed(void *raw_state, const ev_head *head,
                                           const editorial_rule_slot_removed *event) {
    (void)head;
    if (raw_state == NULL || event == NULL || !rules_all_zero(event->reserved, sizeof event->reserved)) return;
    (void)rules_apply_slot_remove(raw_state, event->event_id, event->channel);
}

void editorial_rules_rules_on_week_batch_set(void *raw_state, const ev_head *head,
                                             const editorial_rule_week_batch *event) {
    (void)head;
    if (raw_state == NULL || event == NULL || !rules_all_zero(event->reserved, sizeof event->reserved)) return;
    (void)rules_apply_week_batch(raw_state, event->channel, event->enabled);
}

static bool fold_week_batch(rules_state *state, const ev_head *head, const unsigned char *bytes) {
    editorial_rule_week_batch event;
    if (head->kind != EDITORIAL_RULE_WEEK_BATCH_SET || head->len != EDITORIAL_RULE_WEEK_BATCH_BYTES) return false;
    memcpy(&event, bytes, sizeof event);
    editorial_rules_rules_on_week_batch_set(state, head, &event);
    return true;
}

static bool fold_fixed(rules_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_RULE_ZONE_SET && head->len == EDITORIAL_RULE_ZONE_SET_BYTES) {
        editorial_rule_zone_set event;
        memcpy(&event, bytes, sizeof event);
        editorial_rules_rules_on_zone_set(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_RULE_CADENCE_SET && head->len == EDITORIAL_RULE_CADENCE_SET_BYTES) {
        editorial_rule_cadence_set event;
        memcpy(&event, bytes, sizeof event);
        editorial_rules_rules_on_cadence_set(state, head, &event);
        return true;
    }
    return fold_week_batch(state, head, bytes);
}

static bool fold_quiet(rules_state *state, const ev_head *head, const unsigned char *bytes) {
    editorial_rule_quiet_date event;
    if (head->len != EDITORIAL_RULE_QUIET_DATE_BYTES) return false;
    memcpy(&event, bytes, sizeof event);
    if (head->kind == EDITORIAL_RULE_QUIET_DATE_SET) {
        editorial_rules_rules_on_add_quiet(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_RULE_QUIET_DATE_REMOVED) {
        editorial_rules_rules_on_del_quiet(state, head, &event);
        return true;
    }
    return false;
}

static bool fold_term(rules_state *state, const ev_head *head, const unsigned char *bytes) {
    editorial_rule_term event;
    ev_bytes tail;
    if (head->len < EDITORIAL_RULE_TERM_BYTES) return false;
    memcpy(&event, bytes, sizeof event);
    tail = (ev_bytes){.bytes = bytes + EDITORIAL_RULE_TERM_BYTES, .len = head->len - EDITORIAL_RULE_TERM_BYTES};
    if (head->kind == EDITORIAL_RULE_TERM_ADDED) {
        editorial_rules_rules_on_term_added(state, head, &event, tail);
        return true;
    }
    if (head->kind == EDITORIAL_RULE_TERM_REMOVED) {
        editorial_rules_rules_on_term_removed(state, head, &event, tail);
        return true;
    }
    return false;
}

static bool fold_slot(rules_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_RULE_SLOT_SET && head->len == EDITORIAL_RULE_SLOT_SET_BYTES) {
        editorial_rule_slot_set event;
        memcpy(&event, bytes, sizeof event);
        editorial_rules_rules_on_slot_set(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_RULE_SLOT_REMOVED && head->len == EDITORIAL_RULE_SLOT_REMOVED_BYTES) {
        editorial_rule_slot_removed event;
        memcpy(&event, bytes, sizeof event);
        editorial_rules_rules_on_slot_removed(state, head, &event);
        return true;
    }
    return false;
}

bool rules_fold(rules_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    if (state == NULL || head == NULL || (head->len > 0 && payload == NULL)) return false;
    return fold_fixed(state, head, bytes) || fold_quiet(state, head, bytes) ||
           fold_term(state, head, bytes) || fold_slot(state, head, bytes);
}
