#include <string.h>

#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"

static const char POSTING_ANSWER_LINES_STILL_ONLINE[] = "the message is still online, its deletion waits: ";

static void posting_answer_lines_put_needs_more(posting_view_buf *buf, size_t total, size_t shown) {
    if (total <= shown) return;
    posting_view_buf_cstr(buf, "needs_person_more=");
    posting_view_buf_u64(buf, total - shown);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_answer_lines_end_waiting(posting_view_buf *buf) {
    static const char cut[] = "(cut here: more waits than this answer holds; ask for waiting and alerts)\n";
    posting_view_buf_end_cut(buf, (core_str_t){cut, sizeof cut - 1u});
}

void posting_answer_lines_append_needs(posting_view_buf *buf, const posting_alerts_state *alerts,
                                       const posts_state *posts, size_t max_shown) {
    posting_alerts_need_cursor cursor = {0};
    size_t total = posting_alerts_needs(alerts);
    size_t shown = 0;
    while (shown < max_shown) {
        posting_alerts_need_cursor next;
        const posting_alert_record *record = posting_alerts_next_need(alerts, &cursor, &next);
        const posts_entry *entry;
        if (record == NULL) break;
        entry = posts_find(posts, record->post_id);
        posting_alerts_put_need(buf, record, entry == NULL ? NULL : entry->event_id);
        if (buf->overflow) return;
        cursor = next;
        shown += 1u;
    }
    posting_answer_lines_put_needs_more(buf, total, shown);
}

uint32_t posting_answer_lines_draft_leader(const int64_t *ranks, const uint8_t *members, uint32_t cap,
                                           uint8_t channel) {
    uint32_t leader = cap;
    for (uint32_t slot = 0; slot < cap; slot++) {
        if (members[slot] != channel) continue;
        if (leader == cap || ranks[slot] < ranks[leader]) leader = slot;
    }
    return leader;
}

void posting_answer_lines_join_drafts(const posting_answer_lines_draft_join *join) {
    uint32_t members = 0;
    uint32_t leader = posting_answer_lines_draft_leader(join->ranks, join->members, join->cap, join->channel);
    for (uint32_t slot = 0; slot < join->cap; slot++) {
        if (join->members[slot] == join->channel) members += 1u;
    }
    for (uint32_t slot = 0; slot < join->cap; slot++) {
        if (join->members[slot] != join->channel) continue;
        if (members == 1u) join->members[slot] = 0u;
        else if (slot != leader) join->out_ranks[slot] = POSTING_ORDER_HIDDEN;
    }
}

void posting_answer_lines_alert_id(posting_view_buf *buf, const posting_alert_record *record,
                                   const uint8_t *event_id) {
    posting_view_buf_cstr(buf, "alert kind=");
    posting_view_buf_cstr(buf, posting_alerts_kind_name(record->kind));
    posting_view_buf_id(buf, " subject=", record->subject);
    posting_alerts_put_place(buf, record, event_id);
    posting_view_buf_cstr(buf, " severity=");
    posting_view_buf_cstr(buf, record->severity == POSTING_ALERT_SEVERITY_INFO ? "info" : "person");
    posting_view_buf_cstr(buf, " reason=");
}

void posting_answer_lines_alert_addr(posting_view_buf *buf, core_str_t address, core_str_t remote_id,
                                     bool is_refusal) {
    bool has_address = address.ptr != NULL && address.len > 0u;
    core_str_t shown = address;
    if (!has_address && is_refusal) shown = message_number_shown(remote_id);
    if (shown.len == 0u || shown.ptr == NULL) return;
    posting_view_buf_cstr(buf, has_address ? " address=" : " message=");
    posting_view_buf_plain(buf, shown.ptr, shown.len);
}

void posting_answer_lines_put_alerts_head(posting_view_buf *buf, size_t total, uint32_t dropped) {
    posting_view_buf_cstr(buf, "alerts: ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, " dropped=");
    posting_view_buf_u64(buf, dropped);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_answer_lines_put_leaving_alert(posting_view_buf *buf, const posting_answer_lines_leaving *info) {
    posting_alert_record row = {.kind = POSTING_ALERT_PUB_ATTENTION, .channel = info->channel, .active = 1u, .count = 1u,
                                .first_us = info->changed_us, .last_us = info->changed_us};
    posting_view_buf_id(buf, "alert kind=pub_attention subject=", info->pub_id);
    posting_alerts_put_place(buf, &row, info->event_id);
    posting_view_buf_cstr(buf, info->asks_nothing != 0u ? " severity=info" : " severity=person");
    posting_view_buf_cstr(buf, " reason=the post was withdrawn; ");
    posting_view_buf_cstr(buf, POSTING_ANSWER_LINES_STILL_ONLINE);
    posting_view_buf_cstr(buf, change_held_words(info->why));
    posting_alerts_put_times(buf, &row);
    const posting_answer_lines_leaving_wait step = {.pub_id = info->pub_id, .why = info->why, .channel = info->channel,
                                                    .asks_nothing = info->asks_nothing, .goes_alone = info->goes_alone};
    posting_answer_lines_step_leaving(buf, &step);
}

bool posting_answer_lines_has_own_alert(const posting_alerts_state *alerts,
                                        const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || memcmp(record->subject, pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (record->kind == POSTING_ALERT_PUB_WAIT || record->kind == POSTING_ALERT_UNKNOWN_GAVE_UP) return true;
    }
    return false;
}

static const char WAIT_ANSWER_STEP[] =
    "nothing yet: wait a minute, then call alerts again; it then names resolve to settle this";
static const char RESOLVE_ANSWER_STEP[] = "look at the channel and call resolve to settle it";
static const char SEEN_NOT_FOUND_STEP[] =
    "if it is there, delete it by hand; then call resolve with outcome not_online";

void posting_answer_lines_put_answer_step(posting_view_buf *buf, uint8_t state,
                                          const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                          const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "resolve");
        posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", pub_id);
        return;
    }
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", post_id);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", WAIT_ANSWER_STEP);
}

void posting_answer_lines_put_lost_pub(posting_view_buf *buf, bool is_edit, bool waits_person, bool with_parts) {
    const char *reason = posting_alerts_lost_answer_words(is_edit);
    const char *todo = waits_person ? RESOLVE_ANSWER_STEP : WAIT_ANSWER_STEP;
    if (with_parts) {
        posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", reason);
        posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", todo);
        posting_view_buf_mark_step(buf, waits_person ? "resolve" : "show");
        return;
    }
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, reason);
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, todo);
}

void posting_answer_lines_put_refused_change_reason(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=",
                               posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION,
                                                          POSTING_ALERT_REASON_CHANGE_REFUSED));
}

void posting_answer_lines_put_seen_not_found(posting_view_buf *buf, bool with_step, bool with_parts) {
    const char *reason = posting_alerts_seen_not_found_words();
    if (with_parts) posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", reason);
    else { posting_view_buf_cstr(buf, " reason="); posting_view_buf_cstr(buf, reason); }
    if (!with_step) return;
    if (with_parts) {
        posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", SEEN_NOT_FOUND_STEP);
        posting_view_buf_mark_step(buf, "resolve");
        return;
    }
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, SEEN_NOT_FOUND_STEP);
}

void posting_answer_lines_not_found_row(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                 const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    posting_view_buf_id(buf, "seen_not_found pub_id=", pub_id);
    posting_view_buf_id(buf, " post_id=", post_id);
    posting_view_buf_cstr(buf, " channel=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, " action=resolve");
    posting_answer_lines_put_seen_not_found(buf, true, false);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_answer_lines_put_settle_show(posting_view_buf *buf, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                          const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_id(buf, "first settle whether the post is online: see the alert with pub_id=", pub_id);
}

bool posting_answer_lines_put_missed_action(posting_view_buf *buf, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_POST_MISSED) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=",
                               posting_alerts_action(record->kind, record->reason, true).name);
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, posting_alerts_advice(record->kind));
    posting_view_buf_put_shut(buf, posting_alerts_advice_sends(record->kind));
    return true;
}

void posting_answer_lines_put_left_reason(posting_view_buf *buf, bool is_double, core_str_t remote_id) {
    core_str_t number = message_number_shown(remote_id);
    posting_view_buf_cstr(buf, live_words_left(is_double));
    posting_view_buf_cstr(buf, " old_message=");
    posting_view_buf_plain(buf, number.ptr, number.len);
}

void posting_answer_lines_put_double_left(posting_view_buf *buf, const live_words_case *item,
                                          const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "resolve");
    posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", pub_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    live_words_typed_step(buf, item, "delete the old post there by hand, then call resolve with outcome not_online");
}

void posting_answer_lines_put_desk_note(posting_view_buf *buf, core_str_t note) {
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", "desk_content");
    if (note.len == 0u || note.ptr == NULL) return;
    posting_view_buf_cstr(buf, " (");
    posting_view_buf_plain(buf, note.ptr, note.len);
    posting_view_buf_raw(buf, ")", 1u);
}

void posting_answer_lines_put_looks_count(posting_view_buf *buf, uint32_t total) {
    posting_view_buf_cstr(buf, "; Simple looked ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, total == 1u ? " time" : " times");
}
