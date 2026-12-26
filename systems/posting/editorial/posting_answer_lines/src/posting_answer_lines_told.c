#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"

void posting_answer_lines_note_told(const posting_alerts_state *alerts, const posts_state *posts, uint8_t post_told[POSTS_CAP]) {
    memset(post_told, 0, POSTS_CAP);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        const posts_entry *entry;
        if (record->active == 0) continue;
        if (record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_APPROVAL_LOST) continue;
        entry = posts_find(posts, record->post_id);
        if (entry == NULL) continue;
        if ((record->kind == POSTING_ALERT_POST_MISSED) != (entry->state == EDITORIAL_POST_SCHEDULED_STATE)) continue;
        post_told[entry - posts->entries] = record->kind;
    }
}
