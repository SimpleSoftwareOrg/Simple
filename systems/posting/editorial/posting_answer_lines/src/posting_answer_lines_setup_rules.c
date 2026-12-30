#include "lib/base/core/str.h"
#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const args_field RULES_FIELD_OFFSET_STD = {"std_offset_s", "Refused: std_offset_s is required.\n",
    "Refused: std_offset_s must be -64800..64800.\n", "Refused: std_offset_s must be -64800..64800.\n",
    -EDITORIAL_RULE_OFFSET_LIMIT_S, EDITORIAL_RULE_OFFSET_LIMIT_S};
static const args_field RULES_FIELD_OFFSET_DST = {"dst_offset_s", "Refused: dst_offset_s is required.\n",
    "Refused: dst_offset_s must be -64800..64800.\n", "Refused: dst_offset_s must be -64800..64800.\n",
    -EDITORIAL_RULE_OFFSET_LIMIT_S, EDITORIAL_RULE_OFFSET_LIMIT_S};
static const args_field RULES_FIELD_CHANNEL = {"channel", "Refused: channel is required (1..16).\n",
    "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1, EDITORIAL_CHANNELS_MAX};
static const args_field RULES_FIELD_EVENT_ID = {"event_id", "Refused: event_id is required (32 lowercase hex).\n",
    "Refused: event_id must be 32 lowercase hex.\n", "Refused: event_id must be 32 lowercase hex.\n", 0, 0};
static const args_field RULES_FIELD_SECTION = {
    .name = "section", .wrong = "Refused: section must be all, channels, routes, rules, limits, or access.\n",
    .bad = "Refused: section must be all, channels, routes, rules, limits, or access.\n"};
static const char *const RULES_SECTION_NAMES[6] = {"all", "channels", "routes", "rules", "limits", "access"};

enum { RULES_MONTH_LAST = 12, RULES_HOUR_LAST = 23, RULES_MINUTE_LAST = 59, RULES_ORDER_RANK_MAX = 16 };

static bool rules_req_u8(args_reader *reader, const char *name, uint8_t high, uint8_t *out) {
    args_field fld = {name, "Refused: missing required rule field.\n", "Refused: rule field out of range.\n",
                      "Refused: rule field out of range.\n", 0, high};
    uint64_t val = 0u;
    return args_u64(reader, &fld, &val) == ARGS_GIVEN && posting_values_narrow_u8(val, out);
}

static bool rules_opt_cadence(args_reader *reader, editorial_rule_cadence_set *item) {
    args_field f_lead = {"lead_s", NULL, "Refused: lead_s out of range.\n", "Refused: lead_s out of range.\n",
                         0, UINT32_MAX};
    args_field f_gap = {"min_gap_s", NULL, "Refused: min_gap_s out of range.\n", "Refused: min_gap_s out of range.\n",
                        0, UINT32_MAX};
    args_field f_max = {"max_per_day", NULL, "Refused: max_per_day out of range.\n",
                        "Refused: max_per_day out of range.\n", 0, UINT16_MAX};
    args_field f_forbid = {"forbid_prices", NULL, "Refused: forbid_prices must be boolean.\n",
                           "Refused: forbid_prices must be boolean.\n", 0, 0};
    uint64_t v_lead = 0u, v_gap = 0u, v_max = 0u;
    bool forbid = false;
    (void)args_u64(reader, &f_lead, &v_lead);
    (void)args_u64(reader, &f_gap, &v_gap);
    (void)args_u64(reader, &f_max, &v_max);
    (void)args_bool(reader, &f_forbid, &forbid);
    item->forbid_prices = forbid ? 1u : 0u;
    return posting_values_narrow_u32(v_lead, &item->lead_s) && posting_values_narrow_u32(v_gap, &item->min_gap_s) &&
           posting_values_narrow_u16(v_max, &item->max_per_day);
}

bool posting_answer_lines_read_zone(args_reader *reader, editorial_rule_zone_set *item) {
    int64_t std_val = 0, dst_val = 0;
    (void)args_i64(reader, &RULES_FIELD_OFFSET_STD, &std_val);
    (void)args_i64(reader, &RULES_FIELD_OFFSET_DST, &dst_val);
    return posting_values_narrow_i32(std_val, &item->std_offset_s) &&
           posting_values_narrow_i32(dst_val, &item->dst_offset_s) &&
           rules_req_u8(reader, "dst_start_month", RULES_MONTH_LAST, &item->dst_start_month) &&
           rules_req_u8(reader, "dst_start_hour_utc", RULES_HOUR_LAST, &item->dst_start_hour_utc) &&
           rules_req_u8(reader, "dst_end_month", RULES_MONTH_LAST, &item->dst_end_month) &&
           rules_req_u8(reader, "dst_end_hour_utc", RULES_HOUR_LAST, &item->dst_end_hour_utc) &&
           !args_failing(reader) && posting_values_zone_valid(item);
}

bool posting_answer_lines_read_cadence(args_reader *reader, editorial_rule_cadence_set *item) {
    uint64_t raw_ch = 0u;
    (void)args_u64(reader, &RULES_FIELD_CHANNEL, &raw_ch);
    return posting_values_narrow_u8(raw_ch, &item->channel) && rules_opt_cadence(reader, item) &&
           rules_req_u8(reader, "pref_hour", RULES_HOUR_LAST, &item->pref_hour) &&
           rules_req_u8(reader, "pref_minute", RULES_MINUTE_LAST, &item->pref_minute) &&
           rules_req_u8(reader, "quiet_weekdays", EDITORIAL_RULE_WEEKDAYS_MASK, &item->quiet_weekdays) &&
           rules_req_u8(reader, "order_rank", RULES_ORDER_RANK_MAX, &item->order_rank) && !args_failing(reader);
}

bool posting_answer_lines_read_slot_id(args_reader *reader, uint8_t event_id[EDITORIAL_ID_BYTES],
                                             uint8_t *channel) {
    core_str_t ev_hex = {0};
    uint64_t raw_ch = 0u;
    (void)args_string(reader, &RULES_FIELD_EVENT_ID, &ev_hex);
    (void)args_u64(reader, &RULES_FIELD_CHANNEL, &raw_ch);
    return !args_failing(reader) && posting_values_parse_hex_id(ev_hex, event_id) &&
           posting_values_narrow_u8(raw_ch, channel);
}

bool posting_answer_lines_setup_parse_section(args_reader *reader, uint8_t *out) {
    core_str_t sec = {0};
    args_rc got = args_string(reader, &RULES_FIELD_SECTION, &sec);
    if (got == ARGS_ABSENT) {
        *out = EDITORIAL_SETUP_SECTION_ALL;
        return true;
    }
    if (got != ARGS_GIVEN) return false;
    for (uint8_t idx = 0u; idx <= EDITORIAL_SETUP_SECTION_MAX; idx++) {
        if (core_str_eq(sec, core_str_from_cstr(RULES_SECTION_NAMES[idx]))) {
            *out = idx;
            return true;
        }
    }
    return false;
}

static void setup_put_impact_channel(posting_view_buf *buf, core_str_t name, uint8_t channel) {
    if (name.len > 0u) {
        posting_view_buf_plain(buf, name.ptr, name.len);
        return;
    }
    posting_view_buf_u64(buf, channel);
}

void posting_answer_lines_held_by_it(posting_view_buf *buf, const posting_answer_lines_impact *info) {
    if (info->count == 0u || info->post_id == NULL) return;
    posting_view_buf_cstr(buf, "Held by it: ");
    posting_view_buf_u64(buf, info->count);
    posting_view_buf_cstr(buf, info->count == 1u ? " planned post, the first " : " planned posts, the first ");
    posting_view_buf_hex(buf, info->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " (");
    setup_put_impact_channel(buf, info->channel_name, info->channel);
    posting_view_buf_cstr(buf, ", ");
    posting_view_buf_plain(buf, info->when.ptr, info->when.len);
    posting_view_buf_cstr(buf, "); each waits for a person.\n");
}

void posting_answer_lines_online_with_it(posting_view_buf *buf, const posting_answer_lines_impact *info) {
    if (info->count == 0u || info->post_id == NULL) return;
    posting_view_buf_cstr(buf, "Online with it: ");
    posting_view_buf_u64(buf, info->count);
    posting_view_buf_cstr(buf, info->count == 1u ? " post, the first " : " posts, the first ");
    posting_view_buf_hex(buf, info->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " (");
    setup_put_impact_channel(buf, info->channel_name, info->channel);
    posting_view_buf_cstr(buf, "); they stay online, look at them.\n");
}

static const args_field LIMITS_FIELD_MISSED = {"missed_limit_s", NULL,
    "Refused: missed_limit_s must be 60..604800 seconds.\n",
    "Refused: missed_limit_s must be 60..604800 seconds.\n",
    EDITORIAL_MISSED_LIMIT_MIN_S, EDITORIAL_MISSED_LIMIT_MAX_S};
static const args_field LIMITS_FIELD_WINDOW = {"planning_window_days", NULL,
    "Refused: planning_window_days must be 1..365 days.\n",
    "Refused: planning_window_days must be 1..365 days.\n",
    EDITORIAL_PLANNING_WINDOW_MIN_DAYS, EDITORIAL_PLANNING_WINDOW_MAX_DAYS};
static const args_field LIMITS_FIELD_PERSON = {"person", "Refused: person is required (1..4294967295).\n",
    "Refused: person must be 1..4294967295.\n", "Refused: person must be 1..4294967295.\n", 1, UINT32_MAX};
static const args_field LIMITS_FIELD_ROLE = {"role", "Refused: role is required (0..2).\n",
    "Refused: role must be 0, 1, or 2.\n", "Refused: role must be 0, 1, or 2.\n", 0, POSTING_ROLE_EDITOR};
static const args_field LIMITS_FIELD_ENABLED = {"enabled", "Refused: enabled boolean is required.\n",
    "Refused: enabled must be true or false.\n", "Refused: enabled must be true or false.\n", 0, 0};

bool posting_answer_lines_read_limits(args_reader *reader, posting_answer_lines_limits *out) {
    uint64_t raw_missed = 0u, raw_window = 0u;
    out->has_missed = args_u64(reader, &LIMITS_FIELD_MISSED, &raw_missed) == ARGS_GIVEN;
    out->has_window = args_u64(reader, &LIMITS_FIELD_WINDOW, &raw_window) == ARGS_GIVEN;
    if (args_failing(reader) || (!out->has_missed && !out->has_window)) return false;
    (void)posting_values_narrow_u32(raw_missed, &out->missed);
    (void)posting_values_narrow_u16(raw_window, &out->window);
    return true;
}

bool posting_answer_lines_read_editor(args_reader *reader, editorial_posting_editor_set *out) {
    uint64_t raw_person = 0u, raw_role = 0u;
    (void)args_u64(reader, &LIMITS_FIELD_PERSON, &raw_person);
    (void)args_u64(reader, &LIMITS_FIELD_ROLE, &raw_role);
    return !args_failing(reader) && posting_values_narrow_u32(raw_person, &out->person) &&
           posting_values_narrow_u8(raw_role, &out->role);
}

bool posting_answer_lines_read_approver(args_reader *reader, editorial_posting_approver_set *out) {
    uint64_t raw_person = 0u;
    bool enabled = false;
    (void)args_u64(reader, &LIMITS_FIELD_PERSON, &raw_person);
    (void)args_bool(reader, &LIMITS_FIELD_ENABLED, &enabled);
    if (args_failing(reader) || !posting_values_narrow_u32(raw_person, &out->person)) return false;
    out->enabled = enabled ? 1u : 0u;
    return true;
}

void posting_answer_lines_put_tail_parts(posting_view_buf *buf, const char *channel_label,
                                         core_str_t channel, bool is_test) {
    posting_part channel_part = core_str_same(channel_label, " channel=") ? POSTING_PART_CHANNEL : POSTING_PART_OTHER;
    if (channel.len > 0u) {
        posting_view_buf_part(buf, channel_part, channel_label);
        posting_view_buf_plain(buf, channel.ptr, channel.len);
    }
    if (is_test) posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, " bot=", "TEST");
    posting_view_buf_part_end(buf);
}

void posting_answer_lines_put_stopped_text(posting_view_buf *buf, const posting_alert_record *stop,
                                           change_held_why why, bool wanted) {
    if (!wanted) {
        posting_view_buf_cstr(buf, "never sent, the post was withdrawn or changed");
        return;
    }
    if (stop == NULL || why == CHANGE_HELD_DISABLED || why == CHANGE_HELD_QUEUED) {
        posting_view_buf_cstr(buf, "waits, ");
        posting_view_buf_cstr(buf, change_held_words(why));
        return;
    }
    posting_view_buf_cstr(buf, "waiting, the channel is stopped: ");
    posting_alerts_put_reason(buf, stop);
}

void posting_answer_lines_put_no_action(posting_view_buf *buf, const char *no_step) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "none");
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", no_step);
    posting_view_buf_mark_step(buf, "none");
}

void posting_answer_lines_put_not_deleted(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "still online: Simple has deleted nothing, delete it there by hand");
}

void posting_answer_lines_put_show_channel(posting_view_buf *buf, core_str_t channel) {
    if (channel.len == 0u) return;
    posting_lines_put_text(buf, "channel_name: ", channel);
    posting_view_buf_raw(buf, "\n", 1u);
}

bool posting_answer_lines_setup_is_other_rule(core_str_t kind) {
    return core_str_eq(kind, core_str_from_cstr("week_batch_add")) ||
           core_str_eq(kind, core_str_from_cstr("week_batch_remove")) ||
           core_str_eq(kind, core_str_from_cstr("route_story")) ||
           core_str_eq(kind, core_str_from_cstr("route_form")) ||
           core_str_eq(kind, core_str_from_cstr("image_form")) ||
           core_str_eq(kind, core_str_from_cstr("test_account")) ||
           core_str_eq(kind, core_str_from_cstr("notices"));
}
