#include <string.h>

#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char *const RULE_ZONE_KEYS[7] = {"kind", "std_offset_s", "dst_offset_s", "dst_start_month", "dst_start_hour_utc", "dst_end_month",
    "dst_end_hour_utc"};
static const char *const RULE_CADENCE_KEYS[10] = {"kind", "channel", "lead_s", "min_gap_s", "max_per_day", "pref_hour", "pref_minute", "quiet_weekdays",
    "forbid_prices", "order_rank"};
static const char *const RULE_DATE_KEYS[2] = {"kind", "local_day"};
static const char *const RULE_TERM_KEYS[2] = {"kind", "term"};
static const char *const RULE_SLOT_KEYS[4] = {"kind", "event_id", "channel", "due_utc"};
static const char *const RULE_SLOT_REM_KEYS[3] = {"kind", "event_id", "channel"};

static const args_field FIELD_KIND = {"kind", "Refused: rule kind is required.\n",
    "Refused: rule kind must be a closed enum string.\n", "Refused: rule kind must be a closed enum string.\n", 0, 0};
static const args_field FIELD_OFFSET_STD = {"std_offset_s", "Refused: std_offset_s is required.\n",
    "Refused: std_offset_s must be -64800..64800.\n", "Refused: std_offset_s must be -64800..64800.\n",
    -EDITORIAL_RULE_OFFSET_LIMIT_S, EDITORIAL_RULE_OFFSET_LIMIT_S};
static const args_field FIELD_OFFSET_DST = {"dst_offset_s", "Refused: dst_offset_s is required.\n",
    "Refused: dst_offset_s must be -64800..64800.\n", "Refused: dst_offset_s must be -64800..64800.\n",
    -EDITORIAL_RULE_OFFSET_LIMIT_S, EDITORIAL_RULE_OFFSET_LIMIT_S};
static const args_field FIELD_CHANNEL = {"channel", "Refused: channel is required (1..16).\n",
    "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1, EDITORIAL_CHANNELS_MAX};
static const args_field FIELD_DAY = {"local_day", "Refused: local_day is required (0..84005).\n",
    "Refused: local_day must be 0..84005.\n", "Refused: local_day must be 0..84005.\n", 0, EDITORIAL_RULE_DAY_MAX};
static const args_field FIELD_TERM = {"term", "Refused: term is required.\n",
    "Refused: term must be valid UTF-8 (1..64 bytes).\n", "Refused: term must be valid UTF-8 (1..64 bytes).\n", 0, 0};
static const args_field FIELD_EVENT_ID = {"event_id", "Refused: event_id is required (32 lowercase hex).\n",
    "Refused: event_id must be 32 lowercase hex.\n", "Refused: event_id must be 32 lowercase hex.\n", 0, 0};
static const args_field FIELD_DUE = {"due_utc", "Refused: due_utc is required.\n",
    "Refused: due_utc must fit i64.\n", "Refused: due_utc must fit i64.\n", INT64_MIN, INT64_MAX};

static bool posting_setup_month_ok(uint8_t month, uint8_t hour) {
    return month >= 1u && month <= 12u && hour <= 23u;
}

static bool posting_setup_offset_ok(int32_t offset_s) {
    return offset_s >= -EDITORIAL_RULE_OFFSET_LIMIT_S && offset_s <= EDITORIAL_RULE_OFFSET_LIMIT_S;
}

static bool posting_setup_zone_valid(const editorial_rule_zone_set *zone) {
    if (!posting_setup_offset_ok(zone->std_offset_s) || !posting_setup_offset_ok(zone->dst_offset_s)) return false;
    if (zone->dst_start_month == 0u && zone->dst_end_month == 0u) {
        return zone->std_offset_s == zone->dst_offset_s && zone->dst_start_hour_utc == 0u && zone->dst_end_hour_utc == 0u;
    }
    return posting_setup_month_ok(zone->dst_start_month, zone->dst_start_hour_utc) &&
           posting_setup_month_ok(zone->dst_end_month, zone->dst_end_hour_utc) &&
           zone->dst_start_month != zone->dst_end_month;
}

static bool posting_setup_req_u8(args_reader *reader, const char *name, uint8_t high, uint8_t *out) {
    args_field fld = {name, "Refused: missing required rule field.\n", "Refused: rule field out of range.\n",
                      "Refused: rule field out of range.\n", 0, high};
    uint64_t val = 0u;
    return args_u64(reader, &fld, &val) == ARGS_GIVEN && posting_setup_narrow_u8(val, out);
}

static bool posting_setup_read_zone(args_reader *reader, editorial_rule_zone_set *item) {
    int64_t std_val = 0, dst_val = 0;
    (void)args_i64(reader, &FIELD_OFFSET_STD, &std_val);
    (void)args_i64(reader, &FIELD_OFFSET_DST, &dst_val);
    return posting_setup_narrow_i32(std_val, &item->std_offset_s) &&
           posting_setup_narrow_i32(dst_val, &item->dst_offset_s) &&
           posting_setup_req_u8(reader, "dst_start_month", 12u, &item->dst_start_month) &&
           posting_setup_req_u8(reader, "dst_start_hour_utc", 23u, &item->dst_start_hour_utc) &&
           posting_setup_req_u8(reader, "dst_end_month", 12u, &item->dst_end_month) &&
           posting_setup_req_u8(reader, "dst_end_hour_utc", 23u, &item->dst_end_hour_utc) &&
           !args_failing(reader) && posting_setup_zone_valid(item);
}

static void posting_setup_rule_zone(posting_setup_run *run) {
    args_keys keys = {.names = RULE_ZONE_KEYS, .count = 7u};
    editorial_rule_zone_set item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated timezone rule.\n"};
    run->setting = POSTING_SETUP_SET_ZONE;
    (void)args_known(run->reader, &keys);
    if (!posting_setup_read_zone(run->reader, &item)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: invalid timezone rule (months 0/0 with equal offsets, or distinct 1..12).\n");
        return;
    }
    if (!posting_setup_emit_rule_zone_set(run->out, &item)) return;
    posting_setup_finish(run, &spec);
}

static bool posting_setup_opt_cadence(args_reader *reader, editorial_rule_cadence_set *item) {
    args_field f_lead = {"lead_s", NULL, "Refused: lead_s out of range.\n", "Refused: lead_s out of range.\n", 0, UINT32_MAX};
    args_field f_gap = {"min_gap_s", NULL, "Refused: min_gap_s out of range.\n", "Refused: min_gap_s out of range.\n", 0, UINT32_MAX};
    args_field f_max = {"max_per_day", NULL, "Refused: max_per_day out of range.\n", "Refused: max_per_day out of range.\n", 0, UINT16_MAX};
    args_field f_forbid = {"forbid_prices", NULL, "Refused: forbid_prices must be boolean.\n", "Refused: forbid_prices must be boolean.\n", 0, 0};
    uint64_t v_lead = 0u, v_gap = 0u, v_max = 0u;
    bool forbid = false;
    (void)args_u64(reader, &f_lead, &v_lead);
    (void)args_u64(reader, &f_gap, &v_gap);
    (void)args_u64(reader, &f_max, &v_max);
    (void)args_bool(reader, &f_forbid, &forbid);
    item->forbid_prices = forbid ? 1u : 0u;
    return posting_setup_narrow_u32(v_lead, &item->lead_s) && posting_setup_narrow_u32(v_gap, &item->min_gap_s) &&
           posting_setup_narrow_u16(v_max, &item->max_per_day);
}

static void posting_setup_rule_cadence(posting_setup_run *run) {
    args_keys keys = {.names = RULE_CADENCE_KEYS, .count = 10u};
    uint64_t raw_ch = 0u;
    editorial_rule_cadence_set item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated cadence rule.\n"};
    run->setting = POSTING_SETUP_SET_CADENCE;
    (void)args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_CHANNEL, &raw_ch);
    if (!posting_setup_narrow_u8(raw_ch, &item.channel) || !posting_setup_opt_cadence(run->reader, &item) ||
        !posting_setup_req_u8(run->reader, "pref_hour", 23u, &item.pref_hour) ||
        !posting_setup_req_u8(run->reader, "pref_minute", 59u, &item.pref_minute) ||
        !posting_setup_req_u8(run->reader, "quiet_weekdays", 127u, &item.quiet_weekdays) ||
        !posting_setup_req_u8(run->reader, "order_rank", 16u, &item.order_rank) || args_failing(run->reader)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: invalid cadence rule field or bound.\n");
        return;
    }
    if (!posting_setup_emit_rule_cadence_set(run->out, &item)) return;
    posting_setup_finish(run, &spec);
}

static bool posting_setup_check_set_op(posting_setup_run *run, bool adding, bool present, bool full) {
    if (adding && present) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_DUPLICATE, "Refused: entry already present.\n");
        return false;
    }
    if (adding && full) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_FULL, "Refused: list is full (max 64).\n");
        return false;
    }
    if (!adding && !present) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_NOT_FOUND, POSTING_SETUP_REASON_NOT_FOUND, "Not found: entry is not set.\n");
        return false;
    }
    return true;
}

static void posting_setup_rule_quiet(posting_setup_run *run, bool adding) {
    args_keys keys = {.names = RULE_DATE_KEYS, .count = 2u};
    int64_t raw_day = 0;
    editorial_rule_quiet_date item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = adding ? "Added quiet date.\n" : "Removed quiet date.\n"};
    run->setting = adding ? POSTING_SETUP_SET_QUIET_ADD : POSTING_SETUP_SET_QUIET_REMOVE;
    (void)args_known(run->reader, &keys);
    (void)args_i64(run->reader, &FIELD_DAY, &raw_day);
    if (args_failing(run->reader) || !posting_setup_narrow_i32(raw_day, &item.local_day)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE, "Refused: local_day must be 0..84005.\n");
        return;
    }
    if (!posting_setup_check_set_op(run, adding, rules_quiet_date_has(run->facts.rules, item.local_day),
                                    run->facts.rules->quiet_count >= RULES_QUIET_DATES_MAX)) return;
    if (adding ? !posting_setup_emit_rule_quiet_set(run->out, &item) : !posting_setup_emit_rule_quiet_rem(run->out, &item)) return;
    posting_setup_finish(run, &spec);
}

static bool posting_setup_term_exists(const rules_state *rules, core_str_t term) {
    for (uint32_t idx = 0u; idx < RULES_TERMS_MAX; idx++) {
        const rules_term_entry *entry = &rules->terms[idx];
        if (entry->used == 1u && entry->length == term.len && memcmp(entry->bytes, term.ptr, term.len) == 0) return true;
    }
    return false;
}

static void posting_setup_emit_term(posting_setup_run *run, bool adding, core_str_t term) {
    editorial_rule_term item = {0};
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED,
                                     .text = adding ? "Added restricted term.\n" : "Removed restricted term.\n"};
    (void)posting_setup_narrow_u8(term.len, &item.term_bytes);
    tail = adding ? posting_setup_emit_rule_term_add(run->out, &item, item.term_bytes)
                  : posting_setup_emit_rule_term_rem(run->out, &item, item.term_bytes);
    if (tail == NULL) return;
    memcpy(tail, term.ptr, item.term_bytes);
    ev_commit(run->out);
    posting_setup_finish(run, &spec);
}

static void posting_setup_rule_term(posting_setup_run *run, bool adding) {
    args_keys keys = {.names = RULE_TERM_KEYS, .count = 2u};
    core_str_t term = {0};
    run->setting = adding ? POSTING_SETUP_SET_TERM_ADD : POSTING_SETUP_SET_TERM_REMOVE;
    (void)args_known(run->reader, &keys);
    (void)args_string(run->reader, &FIELD_TERM, &term);
    if (args_failing(run->reader) || !posting_setup_valid_term_text(term)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: term must be 1..64 bytes of valid UTF-8 with no control bytes.\n");
        return;
    }
    posting_setup_hash_bytes(term.ptr, term.len, run->value_hash);
    run->has_hash = 1u;
    if (!posting_setup_check_set_op(run, adding, posting_setup_term_exists(run->facts.rules, term),
                                    run->facts.rules->term_count >= RULES_TERMS_MAX)) return;
    posting_setup_emit_term(run, adding, term);
}

static bool posting_setup_slot_exists(const rules_state *rules, const uint8_t event_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    for (uint32_t idx = 0u; idx < RULES_SCHEDULED_MAX; idx++) {
        const rules_slot_record *rec = &rules->scheduled[idx];
        if (rec->used == 1u && rec->channel == channel && memcmp(rec->event_id, event_id, EDITORIAL_ID_BYTES) == 0) return true;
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

static bool posting_setup_read_slot_id(args_reader *reader, uint8_t event_id[EDITORIAL_ID_BYTES], uint8_t *channel) {
    core_str_t ev_hex = {0};
    uint64_t raw_ch = 0u;
    (void)args_string(reader, &FIELD_EVENT_ID, &ev_hex);
    (void)args_u64(reader, &FIELD_CHANNEL, &raw_ch);
    return !args_failing(reader) && posting_setup_parse_hex_id(ev_hex, event_id) && posting_setup_narrow_u8(raw_ch, channel);
}

static void posting_setup_rule_slot_set(posting_setup_run *run) {
    args_keys keys = {.names = RULE_SLOT_KEYS, .count = 4u};
    int64_t due_utc = 0;
    editorial_rule_slot_set item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated rule slot.\n"};
    run->setting = POSTING_SETUP_SET_SLOT_SET;
    (void)args_known(run->reader, &keys);
    (void)args_i64(run->reader, &FIELD_DUE, &due_utc);
    if (!posting_setup_read_slot_id(run->reader, item.event_id, &item.channel)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: slot_set requires 32-hex event_id, channel 1..16, and due_utc.\n");
        return;
    }
    item.due_utc = due_utc;
    if (!posting_setup_check_slot_room(run, &item) || !posting_setup_emit_rule_slot_set(run->out, &item)) return;
    posting_setup_finish(run, &spec);
}

static void posting_setup_rule_slot_rem(posting_setup_run *run) {
    args_keys keys = {.names = RULE_SLOT_REM_KEYS, .count = 3u};
    editorial_rule_slot_removed item = {0};
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Removed rule slot.\n"};
    run->setting = POSTING_SETUP_SET_SLOT_REMOVE;
    (void)args_known(run->reader, &keys);
    if (!posting_setup_read_slot_id(run->reader, item.event_id, &item.channel)) {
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
    if (core_str_eq(kind, core_str_from_cstr("week_batch_add")) ||
        core_str_eq(kind, core_str_from_cstr("week_batch_remove")) ||
        core_str_eq(kind, core_str_from_cstr("route_story"))) {
        return;
    }
    if (posting_setup_dispatch_rule_a(run, kind) || posting_setup_dispatch_rule_b(run, kind)) return;
    posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                              "Refused: unknown rule kind.\n");
}
