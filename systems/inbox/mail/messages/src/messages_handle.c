#include <string.h>

#include "systems/inbox/mail/messages/src/messages_internal.h"

static void reject_with(ev_out *out, const uint8_t subject[MAIL_ID_BYTES], uint8_t reason) {
    mail_rejected fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.subject, subject, MAIL_ID_BYTES);
    fact.reason = reason;
    (void)messages_emit_mail_rejected(out, &fact);
}

static uint8_t receive_problem(const mail_receive_message *event) {
    if (!mail_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REJECT_BAD_INPUT;
    if (!mail_valid_channel(event->channel)) return MAIL_REJECT_BAD_CHANNEL;
    if (mail_all_zero(event->ext_id_hash, MAIL_HASH_BYTES)) return MAIL_REJECT_BAD_HASH;
    if (mail_all_zero(event->thread_key_hash, MAIL_HASH_BYTES)) return MAIL_REJECT_BAD_HASH;
    if (mail_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REJECT_BAD_HASH;
    if (mail_all_zero(event->sender_hash, MAIL_HASH_BYTES)) return MAIL_REJECT_BAD_HASH;
    return 0;
}

static bool has_message_room(const mail_messages_book *book) {
    if (mail_find_free_message(book) != MAIL_NO_SLOT) return true;
    return mail_find_evict_message(book) != MAIL_NO_SLOT;
}

static bool has_thread_room(const mail_messages_book *book) {
    if (mail_find_free_thread(book) != MAIL_NO_SLOT) return true;
    return mail_find_evict_thread(book) != MAIL_NO_SLOT;
}

static bool emit_thread_if_new(uint8_t channel, const uint8_t thread_id[MAIL_ID_BYTES], int64_t when_utc, ev_out *out) {
    mail_thread_opened opened = {.opened_utc = when_utc, .channel = channel};
    memcpy(opened.thread_id, thread_id, MAIL_ID_BYTES);
    return messages_emit_mail_thread_opened(out, &opened);
}

static bool check_room_for_receive(const mail_messages_book *book, const uint8_t message_id[MAIL_ID_BYTES],
                                   const uint8_t thread_id[MAIL_ID_BYTES], ev_out *out) {
    if (!has_message_room(book)) {
        reject_with(out, message_id, MAIL_REJECT_FULL);
        return false;
    }
    if (mail_find_thread_slot(book, thread_id) == MAIL_NO_SLOT && !has_thread_room(book)) {
        reject_with(out, thread_id, MAIL_REJECT_FULL);
        return false;
    }
    return true;
}

static void emit_receive_facts(const mail_messages_book *book, const mail_receive_message *event,
                               int64_t when_utc, ev_out *out) {
    mail_message_received fact;
    memset(&fact, 0, sizeof fact);
    if (!mail_messages_derive_id(event->channel, event->ext_id_hash, event->thread_key_hash, fact.message_id)) return;
    if (!mail_messages_derive_thread_id(event->channel, event->thread_key_hash, fact.thread_id)) return;
    if (mail_find_message_slot(book, fact.message_id) != MAIL_NO_SLOT) return;
    if (!check_room_for_receive(book, fact.message_id, fact.thread_id, out)) return;
    if (mail_find_thread_slot(book, fact.thread_id) == MAIL_NO_SLOT) {
        if (!emit_thread_if_new(event->channel, fact.thread_id, when_utc, out)) return;
    }
    memcpy(fact.text_hash, event->text_hash, MAIL_HASH_BYTES);
    memcpy(fact.sender_hash, event->sender_hash, MAIL_HASH_BYTES);
    fact.received_utc = when_utc;
    fact.text_bytes = event->text_bytes;
    fact.channel = event->channel;
    (void)messages_emit_mail_message_received(out, &fact);
}

void messages_on_receive(const ev_view *view, const ev_head *head, const mail_receive_message *event, ev_out *out) {
    const mail_messages_book *book = messages_read_book(view);
    uint8_t zero[MAIL_ID_BYTES] = {0};
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = receive_problem(event);
    if (problem != 0) {
        reject_with(out, zero, problem);
        return;
    }
    emit_receive_facts(book, event, mail_time_seconds(head->time_us), out);
}

static uint8_t mark_problem(const mail_messages_book *book, const mail_mark_state *event,
                            uint8_t target, uint8_t *out_channel) {
    if (!mail_all_zero(event->reserved, sizeof event->reserved) || event->person == 0) return MAIL_REJECT_BAD_INPUT;
    const mail_message_slot *slot = mail_messages_find(book, event->message_id);
    if (slot == NULL) return MAIL_REJECT_NOT_FOUND;
    if (!mail_messages_can_move(slot->state, target)) return MAIL_REJECT_BAD_TRANSITION;
    *out_channel = slot->channel;
    return 0;
}

static uint8_t target_for_kind(uint16_t kind) {
    if (kind == MAIL_MARK_SEEN) return MAIL_STATE_SEEN;
    if (kind == MAIL_MARK_ANSWERED) return MAIL_STATE_ANSWERED;
    if (kind == MAIL_MARK_DROPPED) return MAIL_STATE_DROPPED;
    return MAIL_STATE_EMPTY;
}

static void emit_state_fact(uint8_t target, const mail_state_changed *fact, ev_out *out) {
    if (target == MAIL_STATE_SEEN) (void)messages_emit_mail_message_seen(out, fact);
    else if (target == MAIL_STATE_ANSWERED) (void)messages_emit_mail_message_answered(out, fact);
    else (void)messages_emit_mail_message_dropped(out, fact);
}

static void apply_mark_state(const ev_view *view, const ev_head *head, const mail_mark_state *event,
                             ev_out *out) {
    const mail_messages_book *book = messages_read_book(view);
    uint8_t target = head != NULL ? target_for_kind(head->kind) : MAIL_STATE_EMPTY;
    uint8_t channel = 0;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = mark_problem(book, event, target, &channel);
    if (problem != 0) {
        reject_with(out, event->message_id, problem);
        return;
    }
    mail_state_changed fact = {.changed_utc = mail_time_seconds(head->time_us),
                               .person = event->person, .channel = channel};
    memcpy(fact.message_id, event->message_id, MAIL_ID_BYTES);
    emit_state_fact(target, &fact, out);
}

void messages_on_mark_seen(const ev_view *view, const ev_head *head, const mail_mark_state *event, ev_out *out) {
    apply_mark_state(view, head, event, out);
}

void messages_on_mark_answered(const ev_view *view, const ev_head *head, const mail_mark_state *event, ev_out *out) {
    apply_mark_state(view, head, event, out);
}

void messages_on_mark_dropped(const ev_view *view, const ev_head *head, const mail_mark_state *event, ev_out *out) {
    apply_mark_state(view, head, event, out);
}

static uint8_t retention_problem(const mail_retention_set *event) {
    if (!mail_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REJECT_BAD_INPUT;
    if (!mail_valid_channel(event->channel)) return MAIL_REJECT_BAD_CHANNEL;
    if (!mail_valid_retention(event->open_days) || !mail_valid_retention(event->closed_days)) {
        return MAIL_REJECT_BAD_RETENTION;
    }
    return 0;
}

void messages_on_set_retention(const ev_view *view, const ev_head *head, const mail_retention_set *event, ev_out *out) {
    const mail_messages_book *book = messages_read_book(view);
    uint8_t subject[MAIL_ID_BYTES] = {0};
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    subject[0] = event->channel;
    uint8_t problem = retention_problem(event);
    if (problem != 0) {
        reject_with(out, subject, problem);
        return;
    }
    (void)messages_emit_mail_retention_set(out, event);
}

static void emit_removed_item(const mail_removal_item *item, int64_t now_utc, ev_out *out) {
    mail_message_removed fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.message_id, item->message_id, MAIL_ID_BYTES);
    memcpy(fact.blob_hash, item->text_hash, MAIL_HASH_BYTES);
    fact.removed_utc = now_utc;
    fact.channel = item->channel;
    fact.reason = item->reason;
    (void)messages_emit_mail_message_removed(out, &fact);
}

void messages_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const mail_messages_book *book = messages_read_book(view);
    mail_removal_item last;
    bool has_last = false;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    int64_t now_utc = (int64_t)event->at_s;
    for (uint32_t step = 0; step < MAIL_SWEEP_MAX; step++) {
        mail_removal_item next;
        if (!mail_next_removal_after(book, now_utc, has_last ? &last : NULL, &next)) return;
        emit_removed_item(&next, now_utc, out);
        last = next;
        has_last = true;
    }
}
