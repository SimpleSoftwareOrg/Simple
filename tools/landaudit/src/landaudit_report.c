#include "tools/landaudit/src/landaudit_internal.h"

#include <stdio.h>
#include <string.h>

const char *landaudit_fault_text(landaudit_fault fault) {
    static const char *const texts[] = {
        "fine", "cut off", "bad fields", "bad number", "bad id", "bad question", "bad word", "bad order", "too many"};
    if ((uint32_t)fault >= sizeof texts / sizeof texts[0]) {
        return "unknown fault";
    }
    return texts[fault];
}

const char *landaudit_finding_text(landaudit_finding_kind kind) {
    static const char *const texts[] = {
        "unknown",          "commit_without_landing", "landing_without_commit", "wrong_tree", "missing_number",
        "duplicate_number", "unknown_proof",          "order_differs",          "unread_undo"};
    if ((uint32_t)kind >= sizeof texts / sizeof texts[0]) {
        return "unknown";
    }
    return texts[kind];
}

const char *landaudit_metric_text(landaudit_metric metric) {
    return metric == LANDAUDIT_METRIC_GOOD ? "offered_to_good" : "offered_to_landed";
}

const char *landaudit_aim_text(landaudit_aim aim) {
    if (aim == LANDAUDIT_AIM_MET) return "met";
    if (aim == LANDAUDIT_AIM_NOT_MET) return "not_met";
    return "unknown";
}

landaudit_aim landaudit_aim_of(const landaudit_stats *current, const landaudit_stats *previous) {
    if (current->count == 0u || previous->count == 0u || previous->p50 == 0u) {
        return LANDAUDIT_AIM_UNKNOWN;
    }
    return current->p50 <= previous->p50 / 2u ? LANDAUDIT_AIM_MET : LANDAUDIT_AIM_NOT_MET;
}

void landaudit_format_ratio(uint64_t new_val, uint64_t old_val, char out[32]) {
    if (old_val == 0u) {
        (void)snprintf(out, 32u, "-");
        return;
    }
    uint64_t whole = new_val / old_val;
    uint64_t rem = new_val % old_val;
    uint64_t hundredths = 0u;
    if (rem <= UINT64_MAX / 100u) {
        hundredths = (rem * 100u) / old_val;
    } else {
        uint64_t step = old_val / 100u;
        hundredths = step > 0u ? rem / step : 0u;
        if (hundredths > 99u) hundredths = 99u;
    }
    (void)snprintf(out, 32u, "%llu.%02llu", (unsigned long long)whole, (unsigned long long)hundredths);
}

bool landaudit_emit_line(const landaudit_out *out, core_str_t line) {
    return out != NULL && out->write != NULL && out->write(out->context, line.ptr, line.len);
}

static bool emit_findings(landaudit_state *state, const landaudit_out *out) {
    char date_text[LANDAUDIT_DATE_BYTES + 1];
    for (uint32_t index = 0u; index < state->finding_count; index++) {
        const landaudit_finding *entry = &state->findings[index];
        if (!landaudit_format_day(entry->day_index, date_text)) return false;
        const char *commit_text = entry->commit[0] != '\0' ? entry->commit : "-";
        const char *detail_text = entry->detail[0] != '\0' ? entry->detail : "-";
        char num_text[16];
        if (entry->landing == 0u) {
            (void)snprintf(num_text, sizeof num_text, "-");
        } else {
            (void)snprintf(num_text, sizeof num_text, "%u", entry->landing);
        }
        int len = snprintf(state->line_buf, sizeof state->line_buf, "finding\t%s\t%s\t%s\t%s\t%s\n",
                           landaudit_finding_text(entry->kind), date_text, num_text, commit_text, detail_text);
        if (len <= 0 || (size_t)len >= sizeof state->line_buf) return false;
        if (!landaudit_emit_line(out, (core_str_t){state->line_buf, (size_t)len})) return false;
    }
    return true;
}

static bool emit_times(landaudit_state *state, const landaudit_out *out) {
    char date_text[LANDAUDIT_DATE_BYTES + 1];
    for (uint32_t index = 0u; index < state->day_count; index++) {
        const landaudit_day *day = &state->days[index];
        if (!landaudit_format_day(day->day_index, date_text)) return false;
        for (uint32_t metric = 0u; metric < LANDAUDIT_METRICS_COUNT; metric++) {
            const landaudit_stats *stats = &day->times[metric];
            if (stats->count == 0u) continue;
            int len = snprintf(state->line_buf, sizeof state->line_buf, "time\t%s\t%s\t%llu\t%llu\t%u\n", date_text,
                               landaudit_metric_text(metric), (unsigned long long)stats->p50,
                               (unsigned long long)stats->p90, stats->count);
            if (len <= 0 || (size_t)len >= sizeof state->line_buf) return false;
            if (!landaudit_emit_line(out, (core_str_t){state->line_buf, (size_t)len})) return false;
        }
    }
    return true;
}

static void format_stat_or_dash(const landaudit_stats *stats, bool want_p90, char out[24]) {
    if (stats->count == 0u) {
        (void)snprintf(out, 24u, "-");
        return;
    }
    uint64_t value = want_p90 ? stats->p90 : stats->p50;
    (void)snprintf(out, 24u, "%llu", (unsigned long long)value);
}

static bool emit_one_compare(landaudit_state *state, const landaudit_out *out, landaudit_metric metric) {
    char vals[4][24];
    char ratio[32];
    const landaudit_stats *cur = &state->total_times[metric];
    const landaudit_stats *prev = &state->total_old[metric];
    landaudit_aim aim = landaudit_aim_of(cur, prev);
    format_stat_or_dash(cur, false, vals[0]);
    format_stat_or_dash(cur, true, vals[1]);
    format_stat_or_dash(prev, false, vals[2]);
    format_stat_or_dash(prev, true, vals[3]);
    if (aim == LANDAUDIT_AIM_UNKNOWN) (void)snprintf(ratio, sizeof ratio, "-");
    else landaudit_format_ratio(cur->p50, prev->p50, ratio);
    int len = snprintf(state->line_buf, sizeof state->line_buf, "compare\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n",
                       landaudit_metric_text(metric), vals[0], vals[1], vals[2], vals[3], ratio,
                       landaudit_aim_text(aim));
    if (len <= 0 || (size_t)len >= sizeof state->line_buf) return false;
    return landaudit_emit_line(out, (core_str_t){state->line_buf, (size_t)len});
}

static bool emit_compares(landaudit_state *state, const landaudit_out *out) {
    if (!state->has_old_times) return true;
    for (uint32_t metric = 0u; metric < LANDAUDIT_METRICS_COUNT; metric++) {
        if (!emit_one_compare(state, out, metric)) return false;
    }
    return true;
}

static bool emit_days(landaudit_state *state, const landaudit_out *out) {
    char date_text[LANDAUDIT_DATE_BYTES + 1];
    for (uint32_t index = 0u; index < state->day_count; index++) {
        const landaudit_day *day = &state->days[index];
        if (day->landings == 0u && day->findings == 0u) continue;
        if (!landaudit_format_day(day->day_index, date_text)) return false;
        int len = snprintf(state->line_buf, sizeof state->line_buf, "day\t%s\t%u\t%u\n", date_text, day->landings,
                           day->findings);
        if (len <= 0 || (size_t)len >= sizeof state->line_buf) return false;
        if (!landaudit_emit_line(out, (core_str_t){state->line_buf, (size_t)len})) return false;
    }
    int tail = snprintf(state->line_buf, sizeof state->line_buf, "clean_days\t%u\n", state->clean_days);
    if (tail <= 0 || (size_t)tail >= sizeof state->line_buf) return false;
    return landaudit_emit_line(out, (core_str_t){state->line_buf, (size_t)tail});
}

bool landaudit_write_report(landaudit_state *state, const landaudit_out *out) {
    return emit_findings(state, out) && emit_times(state, out) && emit_compares(state, out) && emit_days(state, out);
}

bool landaudit_write_branch_list(landaudit_state *state, const landaudit_out *out) {
    for (uint32_t index = 0u; index < state->group_count; index++) {
        const landaudit_group *group = &state->groups[index];
        if (!landaudit_group_is_complete(group)) continue;
        const landaudit_commit *entry = &state->commits[group->final_idx];
        const char *undo_word = entry->takes_back == 0u ? "none" : "plain";
        int len = snprintf(state->line_buf, sizeof state->line_buf, "%u\t%s\t%s\t%s\t-\t%llu\t-\t%u\t%s\t-\n",
                           entry->landing, entry->commit, entry->tree, entry->question,
                           (unsigned long long)entry->time_s, entry->takes_back, undo_word);
        if (len <= 0 || (size_t)len >= sizeof state->line_buf) return false;
        if (!landaudit_emit_line(out, (core_str_t){state->line_buf, (size_t)len})) return false;
    }
    return true;
}
