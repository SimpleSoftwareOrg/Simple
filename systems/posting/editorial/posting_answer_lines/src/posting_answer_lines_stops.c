#include <string.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"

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
        if (group->count > 1u && posting_alerts_goes_on_alone(record->kind, record->reason)) continue;
        group->channel = record->channel;
        group->reason = record->reason;
        group->site_id = record->site_id;
    }
}
