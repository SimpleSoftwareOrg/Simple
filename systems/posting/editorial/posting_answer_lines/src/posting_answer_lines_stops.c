#include <string.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

const posting_group_wait posting_answer_lines_stops[POSTING_ANSWER_LINES_STOPS] = {
    {{"desk_runs", "clear", POSTING_ALERT_ARG_SITE, {0}}, POSTING_ALERT_DESK_STOPPED, {0}},
    {{"channels_halted", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_ALERT_CHANNEL_HALTED, {0}}
};

void posting_answer_lines_scan_stops(const posting_alerts_state *alerts, uint8_t kind, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || posting_alerts_stop_kind(record->kind) != kind) continue;
        posting_groups_note(group, record->first_us, record->subject);
        if (group->count > 1u && posting_alerts_ends_by_itself(record->kind, record->reason)) continue;
        group->channel = record->channel;
        group->reason = record->reason;
        group->site_id = record->site_id;
    }
}

const char *posting_answer_lines_key_step(const posting_alerts_state *alerts, uint8_t channel) {
    const posting_alert_record *stop = posting_alerts_stop_of(alerts, channel);
    if (stop == NULL || !posting_alerts_ends_by_itself(stop->kind, stop->reason)) return NULL;
    return posting_halt_step(stop->reason, stop->http_status);
}

bool posting_answer_lines_stays_off(const posting_alerts_state *alerts, uint8_t channel) {
    return posting_alerts_stop_next(alerts, posting_alerts_stop_of(alerts, channel)) == POSTING_HALT_NEXT_STAYS_OFF;
}

void posting_answer_lines_name_stop(const posting_alerts_state *alerts, const posting_group *group, posting_group_line *line) {
    if (group->count == 0u || posting_answer_lines_key_step(alerts, group->channel) == NULL) return;
    line->action = "none";
    line->arg = POSTING_ALERT_ARG_NONE;
}

posting_group_line posting_answer_lines_read_stop(const posting_alerts_state *alerts, size_t index, posting_group *group) {
    const posting_group_wait *stop = &posting_answer_lines_stops[index];
    posting_group_line line = stop->line;
    posting_answer_lines_scan_stops(alerts, stop->kind, group);
    if (stop->kind == POSTING_ALERT_CHANNEL_HALTED) posting_answer_lines_name_stop(alerts, group, &line);
    return line;
}
