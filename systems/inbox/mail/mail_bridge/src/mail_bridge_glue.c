#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/inbox/mail/mail_bridge/src/mail_bridge_internal.h"

static void mail_bridge_thunk_message_ready(const ev_view *view, const ev_head *head,
                                            const unsigned char *payload, ev_out *out) {
    sources_message_ready event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_message_ready(view, head, &event, out);
}

static void mail_bridge_thunk_recipient_blob(const ev_view *view, const ev_head *head,
                                              const unsigned char *payload, ev_out *out) {
    sources_recipient_blob event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_recipient_blob(view, head, &event, out);
}

static void mail_bridge_thunk_long_recipient_blob(const ev_view *view, const ev_head *head,
                                                   const unsigned char *payload, ev_out *out) {
    sources_recipient_blob event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_long_recipient_blob(view, head, &event, out);
}

static void mail_bridge_thunk_long_send_wanted(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    mail_send_wanted event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_long_send_wanted(view, head, &event, out);
}

static void mail_bridge_thunk_send_wanted_page(const ev_view *view, const ev_head *head,
                                               const unsigned char *payload, ev_out *out) {
    mail_send_wanted_page event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_send_wanted_page(view, head, &event, out);
}

static void mail_bridge_thunk_send_wanted(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    mail_send_wanted event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_send_wanted(view, head, &event, out);
}

static void mail_bridge_thunk_send_cancel(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    mail_send_cancel event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_send_cancel(view, head, &event, out);
}

static void mail_bridge_thunk_send_ended(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    sources_send_ended event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_send_ended(view, head, &event, out);
}

static void mail_bridge_thunk_message_received(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    mail_message_received event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_message_received(view, head, &event, out);
}

static void mail_bridge_thunk_blob_stored(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_on_blob_stored(view, head, &event, out);
}

static void mail_bridge_win_thunk_ready(void *state, const ev_head *head,
                                                    const unsigned char *payload) {
    sources_message_ready event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_win_on_ready(state, head, &event);
}

static void mail_bridge_win_thunk_window(void *state, const ev_head *head,
                                                     const unsigned char *payload) {
    sources_message_window event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_win_on_window(state, head, &event);
}

static void mail_bridge_win_thunk_received(void *state, const ev_head *head,
                                                       const unsigned char *payload) {
    mail_message_received event;
    memcpy(&event, payload, sizeof event);
    mail_bridge_win_on_received(state, head, &event);
}

static const ev_emit mail_bridge_long_recipient_blob_emits[] = {
    {.kind = MAIL_RECIPIENT_BLOB_LONG, .most = 1, .entry = &mail_recipient_blob_long_entry},
};

static const ev_emit mail_bridge_long_send_wanted_emits[] = {
    {.kind = SOURCES_SEND_WANTED_LONG, .most = 1, .entry = &sources_send_wanted_long_entry},
};

static const ev_emit mail_bridge_message_ready_emits[] = {
    {.kind = MAIL_RECEIVE_MESSAGE, .most = 1, .entry = &mail_receive_message_entry},
};

static const ev_emit mail_bridge_recipient_blob_emits[] = {
    {.kind = MAIL_RECIPIENT_BLOB, .most = 1, .entry = &mail_recipient_blob_entry},
};

static const ev_emit mail_bridge_send_wanted_emits[] = {
    {.kind = SOURCES_SEND_WANTED, .most = 1, .entry = &sources_send_wanted_entry},
};

static const ev_emit mail_bridge_send_wanted_page_emits[] = {
    {.kind = SOURCES_SEND_WANTED_PAGE, .most = 1, .entry = &sources_send_wanted_page_entry},
};

static const ev_emit mail_bridge_send_cancel_emits[] = {
    {.kind = SOURCES_SEND_CANCEL, .most = 1, .entry = &sources_send_cancel_entry},
};

static const ev_emit mail_bridge_send_ended_emits[] = {
    {.kind = MAIL_SEND_ENDED, .most = 1, .entry = &mail_send_ended_entry},
};

static const ev_emit mail_bridge_message_received_emits[] = {
    {.kind = MAIL_RECEIVE_WINDOW, .most = 1, .entry = &mail_receive_window_entry},
};

static const ev_handler mail_bridge_handlers[] = {
    {.kind = SOURCES_MESSAGE_READY, .least = sizeof(sources_message_ready),
     .entry = &sources_message_ready_entry, .handle = mail_bridge_thunk_message_ready,
     .emits = mail_bridge_message_ready_emits, .emit_count = 1},
    {.kind = SOURCES_RECIPIENT_BLOB, .least = sizeof(sources_recipient_blob),
     .entry = &sources_recipient_blob_entry, .handle = mail_bridge_thunk_recipient_blob,
     .emits = mail_bridge_recipient_blob_emits, .emit_count = 1},
    {.kind = MAIL_SEND_WANTED, .least = sizeof(mail_send_wanted), .entry = &mail_send_wanted_entry,
     .handle = mail_bridge_thunk_send_wanted, .emits = mail_bridge_send_wanted_emits, .emit_count = 1},
    {.kind = MAIL_SEND_CANCEL, .least = sizeof(mail_send_cancel), .entry = &mail_send_cancel_entry,
     .handle = mail_bridge_thunk_send_cancel, .emits = mail_bridge_send_cancel_emits, .emit_count = 1},
    {.kind = SOURCES_SEND_ENDED, .least = sizeof(sources_send_ended), .entry = &sources_send_ended_entry,
     .handle = mail_bridge_thunk_send_ended, .emits = mail_bridge_send_ended_emits, .emit_count = 1},
    {.kind = MAIL_MESSAGE_RECEIVED, .least = sizeof(mail_message_received),
     .entry = &mail_message_received_entry, .handle = mail_bridge_thunk_message_received,
     .emits = mail_bridge_message_received_emits, .emit_count = 1},
    {.kind = MAIL_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = mail_bridge_thunk_blob_stored},
    {.kind = SOURCES_RECIPIENT_BLOB_LONG, .least = sizeof(sources_recipient_blob),
     .entry = &sources_recipient_blob_long_entry, .handle = mail_bridge_thunk_long_recipient_blob,
     .emits = mail_bridge_long_recipient_blob_emits, .emit_count = 1},
    {.kind = MAIL_SEND_WANTED_LONG, .least = sizeof(mail_send_wanted),
     .entry = &mail_send_wanted_long_entry, .handle = mail_bridge_thunk_long_send_wanted,
     .emits = mail_bridge_long_send_wanted_emits, .emit_count = 1},
    {.kind = MAIL_SEND_WANTED_PAGE, .least = sizeof(mail_send_wanted_page),
     .entry = &mail_send_wanted_page_entry, .handle = mail_bridge_thunk_send_wanted_page,
     .emits = mail_bridge_send_wanted_page_emits, .emit_count = 1},
};

static const ev_fold mail_bridge_windows_folds[] = {
    {.kind = SOURCES_MESSAGE_READY, .least = sizeof(sources_message_ready),
     .entry = &sources_message_ready_entry, .fold = mail_bridge_win_thunk_ready},
    {.kind = SOURCES_MESSAGE_WINDOW, .least = sizeof(sources_message_window),
     .entry = &sources_message_window_entry, .fold = mail_bridge_win_thunk_window},
    {.kind = MAIL_MESSAGE_RECEIVED, .least = sizeof(mail_message_received),
     .entry = &mail_message_received_entry, .fold = mail_bridge_win_thunk_received},
};

static const ev_selector mail_bridge_selectors[] = {
    {.name = "mail.bridge_windows", .offset = 0, .bytes = sizeof(mail_bridge_state),
     .folds = mail_bridge_windows_folds,
     .fold_count = sizeof mail_bridge_windows_folds / sizeof mail_bridge_windows_folds[0]},
};

static const ev_read mail_bridge_reads[] = {
    {.selector = "mail.bridge_windows", .bytes = sizeof(mail_bridge_state)},
};

const ev_module mail_bridge_module = {
    .name = "mail.bridge",
    .handlers = mail_bridge_handlers,
    .handler_count = sizeof mail_bridge_handlers / sizeof mail_bridge_handlers[0],
    .reads = mail_bridge_reads,
    .read_count = sizeof mail_bridge_reads / sizeof mail_bridge_reads[0],
    .selectors = mail_bridge_selectors,
    .selector_count = sizeof mail_bridge_selectors / sizeof mail_bridge_selectors[0],
    .state_bytes = sizeof(mail_bridge_state),
};

const mail_bridge_state *mail_bridge_read_windows(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_bridge_state));
}

bool mail_bridge_emit_receive_message(ev_out *out, const mail_receive_message *event) {
    unsigned char *payload = ev_reserve(out, MAIL_RECEIVE_MESSAGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_recipient_blob(ev_out *out, const mail_recipient_blob *event) {
    unsigned char *payload = ev_reserve(out, MAIL_RECIPIENT_BLOB, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_long_recipient_blob(ev_out *out, const mail_recipient_blob *event) {
    unsigned char *payload = ev_reserve(out, MAIL_RECIPIENT_BLOB_LONG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_long_send_wanted(ev_out *out, const sources_send_wanted *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SEND_WANTED_LONG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_send_wanted(ev_out *out, const sources_send_wanted *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SEND_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_send_wanted_page(ev_out *out, const sources_send_wanted_page *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SEND_WANTED_PAGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_send_cancel(ev_out *out, const sources_send_cancel *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SEND_CANCEL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_send_ended(ev_out *out, const mail_send_ended *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SEND_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_bridge_emit_receive_window(ev_out *out, const mail_receive_window *event) {
    unsigned char *payload = ev_reserve(out, MAIL_RECEIVE_WINDOW, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
