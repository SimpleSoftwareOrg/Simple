#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/waiting_summary/src/waiting_summary_internal.h"

static bool summary_message_removed(const waiting_summary_scratch *scratch, size_t count,
                                    const uint8_t message_id[MAIL_ID_BYTES]) {
    if (scratch == NULL) return false;
    for (size_t index = 0; index < count; index++) {
        if (memcmp(scratch->message_removals[index].message_id, message_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool summary_reply_removed(const waiting_summary_scratch *scratch, size_t count,
                                  const uint8_t reply_id[MAIL_ID_BYTES]) {
    if (scratch == NULL) return false;
    for (size_t index = 0; index < count; index++) {
        if (memcmp(scratch->reply_removals[index].reply_id, reply_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

static void summary_add_waiting(mail_waiting_summary *summary, bool *has_oldest, int64_t received_utc) {
    if (!*has_oldest || received_utc < summary->oldest_received_utc) {
        summary->oldest_received_utc = received_utc;
        *has_oldest = true;
    }
    summary->waiting_count += 1U;
}

static void summary_scan_messages(const mail_messages_book *messages,
                                  const waiting_summary_scratch *scratch, size_t removed_count,
                                  mail_waiting_summary *summary) {
    bool has_oldest = false;
    if (messages == NULL) return;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state != MAIL_STATE_NEW && slot->state != MAIL_STATE_SEEN) continue;
        if (summary_message_removed(scratch, removed_count, slot->message_id)) continue;
        summary_add_waiting(summary, &has_oldest, slot->received_utc);
    }
}

static bool summary_reply_counts(uint8_t state) {
    return state == MAIL_REPLY_STATE_APPROVED || state == MAIL_REPLY_STATE_READY ||
           state == MAIL_REPLY_STATE_UNKNOWN;
}

static void summary_scan_replies(const mail_replies_book *replies,
                                 const waiting_summary_scratch *scratch, size_t removed_count,
                                 mail_waiting_summary *summary) {
    if (replies == NULL) return;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &replies->replies[index];
        if (slot->state == MAIL_REPLY_STATE_EMPTY || slot->swept != 0U) continue;
        if (!summary_reply_counts(slot->state)) continue;
        if (summary_reply_removed(scratch, removed_count, slot->reply_id)) continue;
        summary->replies_pending_count += 1U;
    }
}

mail_waiting_summary waiting_summary_compute(const mail_messages_book *messages, const mail_replies_book *replies) {
    mail_waiting_summary summary;
    memset(&summary, 0, sizeof summary);
    summary_scan_messages(messages, NULL, 0, &summary);
    summary_scan_replies(replies, NULL, 0, &summary);
    return summary;
}

mail_waiting_summary waiting_summary_effective(const mail_messages_book *messages,
                                               const mail_replies_book *replies, int64_t now_utc,
                                               waiting_summary_scratch *scratch) {
    mail_waiting_summary summary;
    size_t message_removals = 0;
    size_t reply_removals = 0;
    memset(&summary, 0, sizeof summary);
    if (scratch == NULL) return waiting_summary_compute(messages, replies);
    if (messages != NULL) {
        message_removals = mail_messages_removal_queue(messages, now_utc,
                                                       scratch->message_removals, (size_t)MAIL_SWEEP_MAX);
    }
    if (replies != NULL) {
        reply_removals = mail_replies_removal_queue(replies, now_utc,
                                                    scratch->reply_removals, (size_t)MAIL_REPLIES_SWEEP_MAX);
    }
    summary_scan_messages(messages, scratch, message_removals, &summary);
    summary_scan_replies(replies, scratch, reply_removals, &summary);
    return summary;
}

bool waiting_summary_same(const mail_waiting_summary *left, const mail_waiting_summary *right) {
    if (left == NULL || right == NULL) return false;
    if (left->waiting_count != right->waiting_count) return false;
    if (left->oldest_received_utc != right->oldest_received_utc) return false;
    return left->replies_pending_count == right->replies_pending_count;
}
