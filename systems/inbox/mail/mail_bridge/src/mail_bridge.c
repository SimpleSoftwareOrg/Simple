#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/mail_bridge/src/mail_bridge_internal.h"
#include "systems/inbox/mail/messages/messages.h"

static mail_bridge_pending *mail_bridge_ready_for(mail_bridge_state *state,
                                                   const uint8_t message_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_BRIDGE_PENDING_CAP; index++) {
        mail_bridge_pending *entry = &state->pending[index];
        if (entry->used == 0 || entry->ready == 0) continue;
        if (memcmp(entry->message_id, message_id, MAIL_ID_BYTES) == 0) return entry;
    }
    return NULL;
}

static const mail_bridge_pending *mail_bridge_ready_view(const mail_bridge_state *state,
                                                          const uint8_t message_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_BRIDGE_PENDING_CAP; index++) {
        const mail_bridge_pending *entry = &state->pending[index];
        if (entry->used == 0 || entry->ready == 0) continue;
        if (memcmp(entry->message_id, message_id, MAIL_ID_BYTES) == 0) return entry;
    }
    return NULL;
}

void mail_bridge_on_message_ready(const ev_view *view, const ev_head *head,
                                  const sources_message_ready *event, ev_out *out) {
    mail_receive_message translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_receive_message(out, &translated);
}

void mail_bridge_on_recipient_blob(const ev_view *view, const ev_head *head,
                                   const sources_recipient_blob *event, ev_out *out) {
    mail_recipient_blob translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_recipient_blob(out, &translated);
}

void mail_bridge_on_long_recipient_blob(const ev_view *view, const ev_head *head,
                                        const sources_recipient_blob *event, ev_out *out) {
    mail_recipient_blob translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_long_recipient_blob(out, &translated);
}

void mail_bridge_on_long_send_wanted(const ev_view *view, const ev_head *head,
                                     const mail_send_wanted *event, ev_out *out) {
    sources_send_wanted translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_long_send_wanted(out, &translated);
}

void mail_bridge_on_send_wanted_page(const ev_view *view, const ev_head *head,
                                     const mail_send_wanted_page *event, ev_out *out) {
    sources_send_wanted_page translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_send_wanted_page(out, &translated);
}

void mail_bridge_on_send_wanted(const ev_view *view, const ev_head *head,
                                const mail_send_wanted *event, ev_out *out) {
    sources_send_wanted translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_send_wanted(out, &translated);
}

void mail_bridge_on_send_cancel(const ev_view *view, const ev_head *head,
                                const mail_send_cancel *event, ev_out *out) {
    sources_send_cancel translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_send_cancel(out, &translated);
}

void mail_bridge_on_send_ended(const ev_view *view, const ev_head *head,
                               const sources_send_ended *event, ev_out *out) {
    mail_send_ended translated;
    (void)view;
    (void)head;
    memcpy(&translated, event, sizeof translated);
    (void)mail_bridge_emit_send_ended(out, &translated);
}

void mail_bridge_on_message_received(const ev_view *view, const ev_head *head,
                                     const mail_message_received *event, ev_out *out) {
    const mail_bridge_state *state = mail_bridge_read_windows(view);
    const mail_bridge_pending *entry;
    (void)head;
    if (state == NULL) return;
    entry = mail_bridge_ready_view(state, event->message_id);
    if (entry == NULL) return;
    (void)mail_bridge_emit_receive_window(out, &entry->window);
}

void mail_bridge_on_blob_stored(const ev_view *view, const ev_head *head,
                                const io_blob_stored *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    (void)out;
}

void mail_bridge_win_on_ready(void *state, const ev_head *head,
                                          const sources_message_ready *event) {
    mail_bridge_state *bridge = state;
    mail_bridge_pending *entry;
    (void)head;
    if (bridge == NULL) return;
    entry = &bridge->pending[bridge->next % MAIL_BRIDGE_PENDING_CAP];
    bridge->next = (bridge->next + 1u) % MAIL_BRIDGE_PENDING_CAP;
    memset(entry, 0, sizeof *entry);
    if (!mail_messages_derive_id(event->channel, event->ext_id_hash, event->thread_key_hash, entry->message_id)) return;
    memcpy(entry->window.ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES);
    entry->window.channel = event->channel;
    entry->used = 1;
}

void mail_bridge_win_on_window(void *state, const ev_head *head,
                                           const sources_message_window *event) {
    mail_bridge_state *bridge = state;
    (void)head;
    if (bridge == NULL || event->window_closes_utc <= 0) return;
    for (uint32_t index = 0; index < MAIL_BRIDGE_PENDING_CAP; index++) {
        mail_bridge_pending *entry = &bridge->pending[index];
        if (entry->used == 0 || entry->ready != 0 || entry->window.channel != event->channel) continue;
        if (memcmp(entry->window.ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES) != 0) continue;
        memcpy(&entry->window, event, sizeof entry->window);
        entry->ready = 1;
        return;
    }
}

void mail_bridge_win_on_received(void *state, const ev_head *head,
                                             const mail_message_received *event) {
    mail_bridge_state *bridge = state;
    mail_bridge_pending *entry;
    (void)head;
    if (bridge == NULL) return;
    entry = mail_bridge_ready_for(bridge, event->message_id);
    if (entry != NULL) memset(entry, 0, sizeof *entry);
}
