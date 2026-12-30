#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char *const RULE_ZONE_KEYS[7] = {"kind", "std_offset_s", "dst_offset_s", "dst_start_month",
    "dst_start_hour_utc", "dst_end_month", "dst_end_hour_utc"};
static const char *const RULE_CADENCE_KEYS[10] = {"kind", "channel", "lead_s", "min_gap_s", "max_per_day",
    "pref_hour", "pref_minute", "quiet_weekdays", "forbid_prices", "order_rank"};
static const char *const RULE_DATE_KEYS[2] = {"kind", "local_day"};
static const char *const RULE_TERM_KEYS[2] = {"kind", "term"};
static const char *const RULE_SLOT_KEYS[4] = {"kind", "event_id", "channel", "due_utc"};
static const char *const RULE_SLOT_REM_KEYS[3] = {"kind", "event_id", "channel"};

static const args_field FIELD_KIND = {"kind", "Refused: rule kind is required.\n",
    "Refused: rule kind must be a closed enum string.\n", "Refused: rule kind must be a closed enum string.\n", 0, 0};
static const args_field FIELD_DAY = {"local_day", "Refused: local_day is required (0..84005).\n",
    "Refused: local_day must be 0..84005.\n", "Refused: local_day must be 0..84005.\n", 0, EDITORIAL_RULE_DAY_MAX};
static const args_field FIELD_TERM = {"term", "Refused: term is required.\n",
    "Refused: term must be valid UTF-8 (1..64 bytes).\n", "Refused: term must be valid UTF-8 (1..64 bytes).\n", 0, 0};
static const args_field FIELD_DUE = {"due_utc", "Refused: due_utc is required.\n",
    "Refused: due_utc must fit i64.\n", "Refused: due_utc must fit i64.\n", INT64_MIN, INT64_MAX};

static void posting_setup_rule_zone(posting_setup_run *run) {
    args_keys keys = {.names = RULE_ZONE_KEYS, .count = sizeof RULE_ZONE_KEYS / sizeof RULE_ZONE_KEYS[0]};
    editorial_rule_zone_set item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated timezone rule.\n"};
    posting_zone_setting zone;
    run->setting = POSTING_SETUP_SET_ZONE;
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_zone(run->reader, &item) || args_failing(run->reader)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: invalid timezone rule (months 0/0 with equal offsets, or distinct 1..12).\n");
        return;
    }
    if (!posting_setup_emit_rule_zone_set(run->out, &item)) return;
    memcpy(&zone, &item, sizeof zone);
    posting_setup_finish_ahead(run, &spec, (drafting_outlook){.zone = &zone});
}

static bool posting_setup_prices_on(const posting_setup_run *run, const editorial_rule_cadence_set *item) {
    const rules_cadence_set *before = rules_channel_of(run->facts.rules, item->channel);
    return item->forbid_prices == 1u && (before == NULL || before->forbid_prices == 0u);
}

static void posting_setup_rule_cadence(posting_setup_run *run) {
    args_keys keys = {.names = RULE_CADENCE_KEYS, .count = sizeof RULE_CADENCE_KEYS / sizeof RULE_CADENCE_KEYS[0]};
    editorial_rule_cadence_set item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated cadence rule.\n"};
    run->setting = POSTING_SETUP_SET_CADENCE;
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_cadence(run->reader, &item) || args_failing(run->reader)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: invalid cadence rule field or bound.\n");
        return;
    }
    if (!posting_setup_emit_rule_cadence_set(run->out, &item)) return;
    posting_setup_finish_cadence(run, &spec, &item, posting_setup_prices_on(run, &item));
}

static bool posting_setup_check_set_op(posting_setup_run *run, bool adding, bool present, bool full) {
    if (adding && present) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_DUPLICATE,
                                  "Refused: entry already present.\n");
        return false;
    }
    if (adding && full) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_FULL,
                                  "Refused: list is full (max 64).\n");
        return false;
    }
    if (!adding && !present) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_NOT_FOUND, POSTING_SETUP_REASON_NOT_FOUND,
                                  "Not found: entry is not set.\n");
        return false;
    }
    return true;
}

static void posting_setup_emit_quiet(posting_setup_run *run, bool adding, int32_t local_day) {
    editorial_rule_quiet_date item = {.local_day = local_day};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED,
                                     .text = adding ? "Added quiet date.\n" : "Removed quiet date.\n"};
    if (!posting_setup_check_set_op(run, adding, rules_quiet_date_has(run->facts.rules, item.local_day),
                                    run->facts.rules->quiet_count >= RULES_QUIET_DATES_MAX)) return;
    if (adding ? !posting_setup_emit_rule_quiet_set(run->out, &item)
               : !posting_setup_emit_rule_quiet_rem(run->out, &item)) return;
    if (adding) posting_setup_finish_quiet(run, &spec, &(posting_setup_quiet){.local_day = item.local_day});
    else posting_setup_finish(run, &spec);
}

static void posting_setup_rule_quiet(posting_setup_run *run, bool adding) {
    args_keys keys = {.names = RULE_DATE_KEYS, .count = sizeof RULE_DATE_KEYS / sizeof RULE_DATE_KEYS[0]};
    int32_t local_day = 0;
    run->setting = adding ? POSTING_SETUP_SET_QUIET_ADD : POSTING_SETUP_SET_QUIET_REMOVE;
    args_known(run->reader, &keys);
    int64_t raw_day = args_i64_or(run->reader, &FIELD_DAY, 0);
    if (args_failing(run->reader) || !core_narrow_i32(raw_day, &local_day)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: local_day must be 0..84005.\n");
        return;
    }
    posting_setup_emit_quiet(run, adding, local_day);
}

static bool posting_setup_term_exists(const rules_state *rules, core_str_t term) {
    for (uint32_t idx = 0u; idx < RULES_TERMS_MAX; idx++) {
        const rules_term_entry *entry = &rules->terms[idx];
        if (entry->used == 1u && entry->length == term.len && memcmp(entry->bytes, term.ptr, term.len) == 0) {
            return true;
        }
    }
    return false;
}

static void posting_setup_emit_term(posting_setup_run *run, bool adding, core_str_t term) {
    editorial_rule_term item = {0};
    uint8_t saved[RULES_TERM_BYTES_MAX];
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED,
                                     .text = adding ? "Added restricted term.\n" : "Removed restricted term.\n"};
    item.term_bytes = core_at_most_u8(term.len, EDITORIAL_RULE_TERM_MAX);
    memcpy(saved, term.ptr, item.term_bytes);
    tail = adding ? posting_setup_emit_rule_term_add(run->out, &item, item.term_bytes)
                  : posting_setup_emit_rule_term_rem(run->out, &item, item.term_bytes);
    if (tail == NULL) return;
    memcpy(tail, saved, item.term_bytes);
    ev_commit(run->out);
    if (adding) posting_setup_finish_term(run, &spec, saved, item.term_bytes);
    else posting_setup_finish(run, &spec);
}

static void posting_setup_rule_term(posting_setup_run *run, bool adding) {
    args_keys keys = {.names = RULE_TERM_KEYS, .count = sizeof RULE_TERM_KEYS / sizeof RULE_TERM_KEYS[0]};
    run->setting = adding ? POSTING_SETUP_SET_TERM_ADD : POSTING_SETUP_SET_TERM_REMOVE;
    args_known(run->reader, &keys);
    core_str_t term = args_string_or(run->reader, &FIELD_TERM, (core_str_t){0});
    if (args_failing(run->reader) || !posting_values_valid_term_text(term)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: term must be 1..64 bytes of valid UTF-8 with no control bytes.\n");
        return;
    }
    posting_values_hash_bytes(term.ptr, term.len, run->value_hash);
    run->has_hash = 1u;
    if (!posting_setup_check_set_op(run, adding, posting_setup_term_exists(run->facts.rules, term),
                                    run->facts.rules->term_count >= RULES_TERMS_MAX)) return;
    posting_setup_emit_term(run, adding, term);
}

static bool posting_setup_slot_exists(const rules_state *rules, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel) {
    for (uint32_t idx = 0u; idx < RULES_SCHEDULED_MAX; idx++) {
        const rules_slot_record *rec = &rules->scheduled[idx];
        if (rec->used == 1u && rec->channel == channel && memcmp(rec->event_id, event_id, EDITORIAL_ID_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

static bool posting_setup_check_slot_room(posting_setup_run *run, const editorial_rule_slot_set *item) {
    if (run->facts.rules->zone_set != 1u) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_NO_ZONE,
                                  "Refused: set timezone rule before setting a rule slot.\n");
        return false;
    }
    if (!posting_setup_slot_exists(run->facts.rules, item->event_id, item->channel) &&
        run->facts.rules->scheduled_count >= RULES_SCHEDULED_MAX) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_FULL,
                                  "Refused: rule slots table is full.\n");
        return false;
    }
    return true;
}

static void posting_setup_rule_slot_set(posting_setup_run *run) {
    args_keys keys = {.names = RULE_SLOT_KEYS, .count = sizeof RULE_SLOT_KEYS / sizeof RULE_SLOT_KEYS[0]};
    editorial_rule_slot_set item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated rule slot.\n"};
    run->setting = POSTING_SETUP_SET_SLOT_SET;
    args_known(run->reader, &keys);
    int64_t due_utc = args_i64_or(run->reader, &FIELD_DUE, 0);
    if (!posting_answer_lines_read_slot_id(run->reader, item.event_id, &item.channel)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: slot_set requires 32-hex event_id, channel 1..16, and due_utc.\n");
        return;
    }
    item.due_utc = due_utc;
    if (!posting_setup_check_slot_room(run, &item) || !posting_setup_emit_rule_slot_set(run->out, &item)) return;
    posting_setup_finish(run, &spec);
}

static void posting_setup_rule_slot_rem(posting_setup_run *run) {
    args_keys keys = {.names = RULE_SLOT_REM_KEYS, .count = sizeof RULE_SLOT_REM_KEYS / sizeof RULE_SLOT_REM_KEYS[0]};
    editorial_rule_slot_removed item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Removed rule slot.\n"};
    run->setting = POSTING_SETUP_SET_SLOT_REMOVE;
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_slot_id(run->reader, item.event_id, &item.channel)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: slot_remove requires 32-hex event_id and channel 1..16.\n");
        return;
    }
    if (!posting_setup_slot_exists(run->facts.rules, item.event_id, item.channel)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_NOT_FOUND, POSTING_SETUP_REASON_NOT_FOUND,
                                  "Not found: rule slot does not exist.\n");
        return;
    }
    if (!posting_setup_emit_rule_slot_rem(run->out, &item)) return;
    posting_setup_finish(run, &spec);
}

static bool posting_setup_dispatch_rule_a(posting_setup_run *run, core_str_t kind) {
    if (core_str_eq(kind, core_str_from_cstr("zone"))) { posting_setup_rule_zone(run); return true; }
    if (core_str_eq(kind, core_str_from_cstr("cadence"))) { posting_setup_rule_cadence(run); return true; }
    if (core_str_eq(kind, core_str_from_cstr("quiet_date_add"))) { posting_setup_rule_quiet(run, true); return true; }
    if (core_str_eq(kind, core_str_from_cstr("quiet_date_remove"))) { posting_setup_rule_quiet(run, false); return true; }
    return false;
}

static bool posting_setup_dispatch_rule_b(posting_setup_run *run, core_str_t kind) {
    if (core_str_eq(kind, core_str_from_cstr("term_add"))) { posting_setup_rule_term(run, true); return true; }
    if (core_str_eq(kind, core_str_from_cstr("term_remove"))) { posting_setup_rule_term(run, false); return true; }
    if (core_str_eq(kind, core_str_from_cstr("slot_set"))) { posting_setup_rule_slot_set(run); return true; }
    if (core_str_eq(kind, core_str_from_cstr("slot_remove"))) { posting_setup_rule_slot_rem(run); return true; }
    return false;
}

void posting_setup_do_rule(posting_setup_run *run) {
    core_str_t kind = {0};
    if (args_string(run->reader, &FIELD_KIND, &kind) != ARGS_GIVEN) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: rule kind is required.\n");
        return;
    }
    if (posting_answer_lines_setup_is_other_rule(kind)) return;
    if (posting_setup_dispatch_rule_a(run, kind) || posting_setup_dispatch_rule_b(run, kind)) return;
    posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                              "Refused: unknown rule kind.\n");
}
