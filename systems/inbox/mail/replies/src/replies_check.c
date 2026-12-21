#include <string.h>

#include "systems/inbox/mail/replies/src/replies_internal.h"

bool mail_reply_older(const mail_reply_slot *left, const mail_reply_slot *right) {
    if (left->created_utc != right->created_utc) return left->created_utc < right->created_utc;
    return memcmp(left->reply_id, right->reply_id, MAIL_ID_BYTES) < 0;
}

bool mail_reply_closed_older(const mail_reply_slot *left, const mail_reply_slot *right) {
    if (left->closed_utc != right->closed_utc) return left->closed_utc < right->closed_utc;
    return memcmp(left->reply_id, right->reply_id, MAIL_ID_BYTES) < 0;
}

bool mail_reply_removal_older(const mail_reply_removal_item *left, const mail_reply_removal_item *right) {
    if (left->deadline_utc != right->deadline_utc) return left->deadline_utc < right->deadline_utc;
    return memcmp(left->reply_id, right->reply_id, MAIL_ID_BYTES) < 0;
}

uint16_t mail_reply_draft_days(const mail_replies_book *book, uint8_t channel) {
    uint16_t days = MAIL_REPLIES_DRAFT_MAX_DAYS;
    if (book == NULL || !mail_reply_valid_channel(channel)) return days;
    const mail_reply_retention_slot *slot = &book->retention[channel - 1U];
    if (slot->configured == 0U) return days;
    if (mail_reply_valid_retention(slot->closed_days) && slot->closed_days < days) days = slot->closed_days;
    if (mail_reply_valid_retention(slot->open_days) && slot->open_days < days) days = slot->open_days;
    return days;
}

uint16_t mail_reply_approved_days(const mail_replies_book *book, uint8_t channel) {
    uint16_t days = MAIL_REPLIES_APPROVED_MAX_DAYS;
    if (book == NULL || !mail_reply_valid_channel(channel)) return days;
    const mail_reply_retention_slot *slot = &book->retention[channel - 1U];
    if (slot->configured == 0U) return days;
    if (mail_reply_valid_retention(slot->open_days) && slot->open_days < MAIL_REPLIES_OPEN_DEFAULT_DAYS) {
        days = slot->open_days;
    }
    return days;
}

static int64_t reply_approved_anchor(const mail_reply_slot *slot) {
    if (slot->approved_utc > 0) return slot->approved_utc;
    if (slot->closed_utc > 0) return slot->closed_utc;
    return slot->created_utc;
}

int64_t mail_replies_deadline(const mail_replies_book *book, const mail_reply_slot *slot, uint8_t *out_reason) {
    int64_t anchor;
    uint16_t days;
    uint8_t reason = MAIL_REMOVE_OPEN_RETENTION;
    if (book == NULL || slot == NULL) return INT64_MAX;
    if (slot->sweep_due != 0U || slot->state == MAIL_REPLY_STATE_WITHDRAWN) {
        if (out_reason != NULL) *out_reason = MAIL_REMOVE_CLOSED_RETENTION;
        return slot->state == MAIL_REPLY_STATE_WITHDRAWN ? slot->closed_utc : 0;
    }
    anchor = slot->created_utc;
    days = mail_reply_draft_days(book, slot->channel);
    if (slot->state != MAIL_REPLY_STATE_DRAFTED) {
        anchor = reply_approved_anchor(slot);
        days = mail_reply_approved_days(book, slot->channel);
        reason = MAIL_REMOVE_CLOSED_RETENTION;
    }
    if (out_reason != NULL) *out_reason = reason;
    return mail_reply_add_days_sat(anchor, days);
}

bool mail_reply_thread_older(const mail_reply_thread_slot *left, const mail_reply_thread_slot *right) {
    if (left->last_inbound_utc != right->last_inbound_utc) return left->last_inbound_utc < right->last_inbound_utc;
    if (left->opened_utc != right->opened_utc) return left->opened_utc < right->opened_utc;
    return memcmp(left->thread_id, right->thread_id, MAIL_ID_BYTES) < 0;
}

uint8_t mail_reply_window_check(const mail_replies_book *book, const mail_reply_thread_slot *thread,
                                int64_t now_utc, int64_t *out_closes_utc) {
    uint32_t window_s = mail_replies_window_s(book, thread->channel);
    int64_t record_close = thread->has_record_close != 0 && thread->record_closes_utc > 0
                               ? thread->record_closes_utc : 0;
    int64_t channel_close = window_s > 0 ? mail_reply_add_window_sat(thread->last_inbound_utc, window_s) : 0;
    return mail_reply_pick_closed_window(now_utc, record_close, channel_close, out_closes_utc);
}
