#ifndef SYSTEMS_INBOX_MAIL_MAIL_BRIDGE_SRC_MAIL_BRIDGE_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_MAIL_BRIDGE_SRC_MAIL_BRIDGE_INTERNAL_H

#include <stdbool.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

__attribute__((warn_unused_result)) const mail_bridge_state *mail_bridge_read_windows(const ev_view *view);

__attribute__((warn_unused_result)) bool mail_bridge_emit_receive_message(ev_out *out, const mail_receive_message *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_recipient_blob(ev_out *out, const mail_recipient_blob *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_long_recipient_blob(ev_out *out, const mail_recipient_blob *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_send_wanted(ev_out *out, const sources_send_wanted *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_long_send_wanted(ev_out *out, const sources_send_wanted *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_send_wanted_page(ev_out *out, const sources_send_wanted_page *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_send_cancel(ev_out *out, const sources_send_cancel *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_send_ended(ev_out *out, const mail_send_ended *event);
__attribute__((warn_unused_result)) bool mail_bridge_emit_receive_window(ev_out *out, const mail_receive_window *event);

void mail_bridge_on_message_ready(const ev_view *view, const ev_head *head,
                                  const sources_message_ready *event, ev_out *out);
void mail_bridge_on_recipient_blob(const ev_view *view, const ev_head *head,
                                   const sources_recipient_blob *event, ev_out *out);
void mail_bridge_on_long_recipient_blob(const ev_view *view, const ev_head *head,
                                        const sources_recipient_blob *event, ev_out *out);
void mail_bridge_on_send_wanted(const ev_view *view, const ev_head *head,
                                const mail_send_wanted *event, ev_out *out);
void mail_bridge_on_long_send_wanted(const ev_view *view, const ev_head *head,
                                     const mail_send_wanted *event, ev_out *out);
void mail_bridge_on_send_wanted_page(const ev_view *view, const ev_head *head,
                                     const mail_send_wanted_page *event, ev_out *out);
void mail_bridge_on_send_cancel(const ev_view *view, const ev_head *head,
                                const mail_send_cancel *event, ev_out *out);
void mail_bridge_on_send_ended(const ev_view *view, const ev_head *head,
                               const sources_send_ended *event, ev_out *out);
void mail_bridge_on_message_received(const ev_view *view, const ev_head *head,
                                     const mail_message_received *event, ev_out *out);
void mail_bridge_on_blob_stored(const ev_view *view, const ev_head *head,
                                const io_blob_stored *event, ev_out *out);

void mail_bridge_win_on_ready(void *state, const ev_head *head,
                                          const sources_message_ready *event);
void mail_bridge_win_on_window(void *state, const ev_head *head,
                                           const sources_message_window *event);
void mail_bridge_win_on_received(void *state, const ev_head *head,
                                             const mail_message_received *event);

#endif
