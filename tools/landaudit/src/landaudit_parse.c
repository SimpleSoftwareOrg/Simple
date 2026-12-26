#include "tools/landaudit/src/landaudit_internal.h"
#include "lib/base/core/parse.h"

#include <stdio.h>
#include <string.h>

enum {
    RECORD_FIELDS = 10,
    OLD_TIME_FIELDS = 2,
    MAX_DAY_INDEX = 2932896,
    DAYS_TO_CIVIL = 719468,
    DAYS_PER_ERA = 146097,
    YEARS_PER_ERA = 400
};

static const uint64_t MAX_TIME_SECONDS = 253402300799ULL;

static bool is_lower_hex_byte(unsigned char value) {
    bool is_digit = value >= (unsigned char)'0' && value <= (unsigned char)'9';
    bool is_alpha = value >= (unsigned char)'a' && value <= (unsigned char)'f';
    return is_digit || is_alpha;
}

bool landaudit_is_hex(core_str_t text, size_t expected) {
    if (text.ptr == NULL || text.len != expected) {
        return false;
    }
    for (size_t index = 0u; index < expected; index++) {
        if (!is_lower_hex_byte((unsigned char)text.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool landaudit_copy_text(char *dest, size_t cap, core_str_t source) {
    if (dest == NULL || cap == 0u || source.len >= cap) {
        return false;
    }
    if (source.len > 0u) {
        memcpy(dest, source.ptr, source.len);
    }
    dest[source.len] = '\0';
    return true;
}

landaudit_date landaudit_date_from_day(uint64_t day_index) {
    uint64_t shifted = day_index + DAYS_TO_CIVIL;
    uint64_t era = shifted / DAYS_PER_ERA;
    uint64_t doe = shifted - era * DAYS_PER_ERA;
    uint64_t yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    uint64_t year = yoe + era * YEARS_PER_ERA;
    uint64_t doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    uint64_t shifted_month = (5u * doy + 2u) / 153u;
    uint64_t day = doy - (153u * shifted_month + 2u) / 5u + 1u;
    uint64_t month = shifted_month < 10u ? shifted_month + 3u : shifted_month - 9u;
    year += month <= 2u ? 1u : 0u;
    return (landaudit_date){year & UINT32_MAX, month & UINT32_MAX, day & UINT32_MAX};
}

landaudit_date landaudit_utc_date(uint64_t seconds) {
    return landaudit_date_from_day(seconds / LANDAUDIT_SECONDS_IN_DAY);
}

bool landaudit_format_day(uint64_t day_index, char out[LANDAUDIT_DATE_BYTES + 1]) {
    if (day_index > MAX_DAY_INDEX) {
        return false;
    }
    landaudit_date date = landaudit_date_from_day(day_index);
    int written = snprintf(out, LANDAUDIT_DATE_BYTES + 1u, "%04u-%02u-%02u", date.year, date.month, date.day);
    return written == LANDAUDIT_DATE_BYTES;
}

static bool take_line(core_str_t *rest, core_str_t *line) {
    if (rest->len == 0u) {
        return false;
    }
    const char *found = memchr(rest->ptr, '\n', rest->len);
    if (found == NULL) {
        *line = *rest;
        rest->ptr += rest->len;
        rest->len = 0u;
        return true;
    }
    size_t length = (size_t)(found - rest->ptr);
    *line = (core_str_t){rest->ptr, length};
    rest->ptr += length + 1u;
    rest->len -= length + 1u;
    return true;
}

static bool parse_strict_u64(core_str_t text, uint64_t *value) {
    if (text.len == 0u || (text.len > 1u && text.ptr[0] == '0')) {
        return false;
    }
    return core_parse_u64(text, value);
}

bool landaudit_parse_seconds(core_str_t text, uint64_t *seconds) {
    return parse_strict_u64(text, seconds) && *seconds <= MAX_TIME_SECONDS;
}

static bool parse_optional_u64(core_str_t text, bool *present, uint64_t *value) {
    if (core_str_eq(text, core_str_from_cstr("-"))) {
        *present = false;
        *value = 0u;
        return true;
    }
    *present = true;
    return parse_strict_u64(text, value);
}

static bool parse_timestamp_u64(core_str_t text, uint64_t *value) {
    if (!core_parse_u64(text, value)) {
        return false;
    }
    return *value <= MAX_TIME_SECONDS;
}

static bool parse_committer_time(core_str_t line, uint64_t *seconds) {
    size_t end = line.len;
    while (end > 0u && line.ptr[end - 1u] != ' ') {
        end -= 1u;
    }
    if (end == 0u) {
        return false;
    }
    size_t time_end = end - 1u;
    size_t time_start = time_end;
    while (time_start > 0u && line.ptr[time_start - 1u] != ' ') {
        time_start -= 1u;
    }
    core_str_t token = {line.ptr + time_start, time_end - time_start};
    return parse_timestamp_u64(token, seconds);
}

static bool parse_commit_header(core_str_t line, landaudit_commit *out_commit, bool *has_tree, bool *has_time) {
    if (core_str_starts_with(line, core_str_from_cstr("tree "))) {
        core_str_t tree_hex = {line.ptr + 5u, line.len - 5u};
        *has_tree = landaudit_is_hex(tree_hex, LANDAUDIT_HEX_ID) &&
                    landaudit_copy_text(out_commit->tree, sizeof out_commit->tree, tree_hex);
        return *has_tree;
    }
    if (core_str_starts_with(line, core_str_from_cstr("committer "))) {
        core_str_t tail = {line.ptr + 10u, line.len - 10u};
        *has_time = parse_committer_time(tail, &out_commit->time_s);
        return *has_time;
    }
    return true;
}

static void apply_landmark(landmark_mark *mark, core_str_t message, landaudit_commit *out_commit) {
    landmark_refusal refusal = landmark_read(message, mark);
    if (refusal.fault != LANDMARK_FINE) {
        out_commit->has_mark = false;
        out_commit->mark_fault = refusal.fault;
        return;
    }
    out_commit->has_mark = true;
    out_commit->mark_fault = LANDMARK_FINE;
    out_commit->landing = mark->landing;
    out_commit->place = mark->place;
    out_commit->total = mark->total;
    out_commit->takes_back = mark->takes_back;
    (void)landaudit_copy_text(out_commit->question, sizeof out_commit->question, mark->question);
}

static bool valid_commit_input(const landaudit_commit_input *input, landaudit_commit *out_commit) {
    if (input == NULL || out_commit == NULL || input->mark == NULL || input->commit_hex == NULL) {
        return false;
    }
    memset(out_commit, 0, sizeof *out_commit);
    core_str_t commit_str = core_str_from_cstr(input->commit_hex);
    if (!landaudit_is_hex(commit_str, LANDAUDIT_HEX_ID)) return false;
    (void)landaudit_copy_text(out_commit->commit, sizeof out_commit->commit, commit_str);
    return true;
}

bool landaudit_parse_commit(const landaudit_commit_input *input, landaudit_commit *out_commit) {
    if (!valid_commit_input(input, out_commit)) return false;
    core_str_t rest = input->raw;
    core_str_t line = {NULL, 0u};
    bool has_tree = false;
    bool has_time = false;
    while (take_line(&rest, &line)) {
        if (line.len == 0u) {
            if (!has_tree || !has_time) return false;
            apply_landmark(input->mark, rest, out_commit);
            return true;
        }
        if (!parse_commit_header(line, out_commit, &has_tree, &has_time)) return false;
    }
    return false;
}

static bool split_tabs(core_str_t line, core_str_t *fields, uint32_t count) {
    core_str_t tab = core_str_from_cstr("\t");
    for (uint32_t index = 0u; index + 1u < count; index++) {
        if (!core_str_split_once(line, tab, &fields[index], &line)) {
            return false;
        }
    }
    fields[count - 1u] = line;
    return core_str_find(line, tab) == CORE_NPOS;
}

static landaudit_fault parse_record_ids(const core_str_t *fields, landaudit_record *rec) {
    uint64_t landing_num = 0u;
    if (!parse_strict_u64(fields[0], &landing_num) || landing_num == 0u || landing_num > UINT32_MAX) {
        return LANDAUDIT_BAD_NUMBER;
    }
    rec->landing = landing_num & UINT32_MAX;
    if (!landaudit_is_hex(fields[1], LANDAUDIT_HEX_ID) || !landaudit_is_hex(fields[2], LANDAUDIT_HEX_ID)) {
        return LANDAUDIT_BAD_ID;
    }
    if (!landaudit_is_hex(fields[3], LANDAUDIT_HEX_QUESTION)) {
        return LANDAUDIT_BAD_QUESTION;
    }
    (void)landaudit_copy_text(rec->commit, sizeof rec->commit, fields[1]);
    (void)landaudit_copy_text(rec->tree, sizeof rec->tree, fields[2]);
    (void)landaudit_copy_text(rec->question, sizeof rec->question, fields[3]);
    return LANDAUDIT_FINE;
}

static bool valid_record_timestamps(const landaudit_record *rec) {
    if (rec->has_offered && rec->offered_s > MAX_TIME_SECONDS) return false;
    if (rec->landed_s > MAX_TIME_SECONDS) return false;
    if (rec->has_good && rec->good_s > MAX_TIME_SECONDS) return false;
    if (rec->has_read_after && rec->read_after_s > MAX_TIME_SECONDS) return false;
    return true;
}

static bool valid_record_order(const landaudit_record *rec) {
    if (rec->has_offered && rec->landed_s < rec->offered_s) {
        return false;
    }
    if (rec->has_offered && rec->has_good && rec->good_s < rec->offered_s) {
        return false;
    }
    return true;
}

static landaudit_fault parse_record_times(const core_str_t *fields, landaudit_record *rec) {
    if (!parse_optional_u64(fields[4], &rec->has_offered, &rec->offered_s) ||
        !parse_strict_u64(fields[5], &rec->landed_s) ||
        !parse_optional_u64(fields[6], &rec->has_good, &rec->good_s) ||
        !parse_optional_u64(fields[9], &rec->has_read_after, &rec->read_after_s)) {
        return LANDAUDIT_BAD_NUMBER;
    }
    if (!valid_record_timestamps(rec)) {
        return LANDAUDIT_BAD_NUMBER;
    }
    return valid_record_order(rec) ? LANDAUDIT_FINE : LANDAUDIT_BAD_ORDER;
}

static landaudit_fault parse_record_undo(const core_str_t *fields, landaudit_record *rec) {
    uint64_t takes_back = 0u;
    if (!parse_strict_u64(fields[7], &takes_back) || takes_back > UINT32_MAX) {
        return LANDAUDIT_BAD_NUMBER;
    }
    rec->takes_back = takes_back & UINT32_MAX;
    if (core_str_eq(fields[8], core_str_from_cstr("none"))) {
        rec->undo_kind = LANDAUDIT_UNDO_NONE;
        return rec->takes_back == 0u ? LANDAUDIT_FINE : LANDAUDIT_BAD_WORD;
    }
    if (core_str_eq(fields[8], core_str_from_cstr("plain"))) {
        rec->undo_kind = LANDAUDIT_UNDO_PLAIN;
        return rec->takes_back > 0u ? LANDAUDIT_FINE : LANDAUDIT_BAD_WORD;
    }
    if (core_str_eq(fields[8], core_str_from_cstr("rule"))) {
        rec->undo_kind = LANDAUDIT_UNDO_RULE;
        return rec->takes_back > 0u ? LANDAUDIT_FINE : LANDAUDIT_BAD_WORD;
    }
    return LANDAUDIT_BAD_WORD;
}

static landaudit_fault parse_one_record(core_str_t line, landaudit_record *rec) {
    core_str_t fields[RECORD_FIELDS];
    memset(rec, 0, sizeof *rec);
    if (!split_tabs(line, fields, RECORD_FIELDS)) {
        return LANDAUDIT_BAD_FIELDS;
    }
    landaudit_fault fault = parse_record_ids(fields, rec);
    if (fault != LANDAUDIT_FINE) return fault;
    fault = parse_record_times(fields, rec);
    if (fault != LANDAUDIT_FINE) return fault;
    return parse_record_undo(fields, rec);
}

landaudit_refusal landaudit_parse_records(landaudit_state *state, core_str_t text) {
    core_str_t rest = text;
    core_str_t line = {NULL, 0u};
    uint32_t line_num = 0u;
    while (rest.len > 0u) {
        line_num += 1u;
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            return (landaudit_refusal){LANDAUDIT_CUT, line_num};
        }
        if (state->record_count >= LANDAUDIT_RECORDS_MOST) {
            return (landaudit_refusal){LANDAUDIT_TOO_MANY, line_num};
        }
        landaudit_fault fault = parse_one_record(line, &state->records[state->record_count]);
        if (fault != LANDAUDIT_FINE) {
            return (landaudit_refusal){fault, line_num};
        }
        state->record_count += 1u;
    }
    return (landaudit_refusal){LANDAUDIT_FINE, 0u};
}

static bool parse_metric_word(core_str_t word, landaudit_metric *metric) {
    if (core_str_eq(word, core_str_from_cstr("offered_to_landed"))) {
        *metric = LANDAUDIT_METRIC_LANDED;
        return true;
    }
    if (core_str_eq(word, core_str_from_cstr("offered_to_good"))) {
        *metric = LANDAUDIT_METRIC_GOOD;
        return true;
    }
    return false;
}

static landaudit_fault parse_old_time_line(landaudit_state *state, core_str_t line) {
    core_str_t fields[OLD_TIME_FIELDS];
    uint64_t seconds = 0u;
    landaudit_metric metric = LANDAUDIT_METRIC_LANDED;
    if (!split_tabs(line, fields, OLD_TIME_FIELDS)) return LANDAUDIT_BAD_FIELDS;
    if (!parse_metric_word(fields[0], &metric)) return LANDAUDIT_BAD_WORD;
    if (!parse_strict_u64(fields[1], &seconds)) return LANDAUDIT_BAD_NUMBER;
    uint32_t total = state->old_count[LANDAUDIT_METRIC_LANDED] + state->old_count[LANDAUDIT_METRIC_GOOD];
    if (total >= LANDAUDIT_OLD_TIMES_MOST) return LANDAUDIT_TOO_MANY;
    uint32_t slot = state->old_count[metric];
    state->old_times[metric][slot] = seconds;
    state->old_count[metric] = slot + 1u;
    return LANDAUDIT_FINE;
}

landaudit_refusal landaudit_parse_old_times(landaudit_state *state, core_str_t text) {
    core_str_t rest = text;
    core_str_t line = {NULL, 0u};
    uint32_t line_num = 0u;
    state->has_old_times = true;
    while (rest.len > 0u) {
        line_num += 1u;
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            return (landaudit_refusal){LANDAUDIT_CUT, line_num};
        }
        landaudit_fault fault = parse_old_time_line(state, line);
        if (fault != LANDAUDIT_FINE) {
            return (landaudit_refusal){fault, line_num};
        }
    }
    return (landaudit_refusal){LANDAUDIT_FINE, 0u};
}
