#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

bool posting_alerts_not_sent(const posting_alert_record *record) {
    return record->active != 0 && record->kind == POSTING_ALERT_POST_MISSED &&
           record->reason == MISSED_WORDS_CHANNEL_OFF;
}

bool posting_alerts_in_line(const posting_alert_record *record, uint8_t channel, int64_t now_utc) {
    int64_t told_utc = posting_view_utc(record->last_us);
    if (!posting_alerts_not_sent(record) || record->channel != channel) return false;
    return now_utc < told_utc || now_utc - told_utc < POSTING_ALERT_NOT_SENT_S;
}

bool posting_alerts_leads_line(const posting_alerts_state *state, const posting_alert_record *record, int64_t now_utc) {
    if (!posting_alerts_in_line(record, record->channel, now_utc)) return false;
    for (const posting_alert_record *other = state->records; other < record; other++) {
        if (posting_alerts_in_line(other, record->channel, now_utc)) return false;
    }
    return true;
}
