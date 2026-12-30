#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"


static void inbox_view_thunk_answered(const ev_view *view, const ev_head *head,
                                      const unsigned char *payload, ev_out *out) {
    mail_inbox_answered event;
    memcpy(&event, payload, sizeof event);
    inbox_view_on_answered(view, head, &event, out);
}

static void inbox_view_roles_book_thunk_added(void *state, const ev_head *head,
                                              const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    inbox_view_roles_book_on_added(state, head, &event, tail);
}

static void inbox_view_roles_book_thunk_named(void *state, const ev_head *head,
                                              const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    inbox_view_roles_book_on_named(state, head, &event, tail);
}

static void inbox_view_roles_book_thunk_email_set(void *state, const ev_head *head,
                                                  const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    inbox_view_roles_book_on_email_set(state, head, &event, tail);
}

static void inbox_view_roles_book_thunk_removed(void *state, const ev_head *head,
                                                const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    inbox_view_roles_book_on_removed(state, head, &event);
}

static void inbox_view_roles_book_thunk_owners_seeded(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    inbox_view_roles_book_on_owners_seeded(state, head, &event, tail);
}

static void inbox_view_access_book_thunk_access_set(void *state, const ev_head *head,
                                                    const unsigned char *payload) {
    mail_access_set event;
    memcpy(&event, payload, sizeof event);
    inbox_view_access_book_on_access_set(state, head, &event);
}

static void inbox_view_access_book_thunk_thread_erased(void *state, const ev_head *head,
                                                       const unsigned char *payload) {
    mail_thread_erased event;
    memcpy(&event, payload, sizeof event);
    inbox_view_access_book_on_thread_erased(state, head, &event);
}

static void inbox_view_audit_book_thunk_viewed(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    mail_inbox_viewed event;
    memcpy(&event, payload, sizeof event);
    inbox_view_audit_book_on_viewed(state, head, &event);
}

static const ev_emit inbox_view_answered_emits[] = {
    {.kind = MAIL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = MAIL_IO_BLOB_PART, .most = INBOX_VIEW_BLOB_PARTS_MAX, .entry = &io_blob_part_entry},
    {.kind = MAIL_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
};

static const ev_handler inbox_view_handlers[] = {
    {.kind = MAIL_INBOX_ANSWERED, .least = sizeof(mail_inbox_answered),
     .entry = &mail_inbox_answered_entry, .handle = inbox_view_thunk_answered,
     .emits = inbox_view_answered_emits,
     .emit_count = sizeof inbox_view_answered_emits / sizeof inbox_view_answered_emits[0]},
};

static const ev_fold inbox_view_roles_book_folds[] = {
    {.kind = INBOX_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = inbox_view_roles_book_thunk_added},
    {.kind = INBOX_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .fold = inbox_view_roles_book_thunk_named},
    {.kind = INBOX_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set),
     .entry = &people_email_set_entry, .fold = inbox_view_roles_book_thunk_email_set},
    {.kind = INBOX_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed),
     .entry = &people_removed_entry, .fold = inbox_view_roles_book_thunk_removed},
    {.kind = INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded),
     .entry = &people_owners_seeded_entry, .fold = inbox_view_roles_book_thunk_owners_seeded},
};

static const ev_fold inbox_view_access_book_folds[] = {
    {.kind = MAIL_ACCESS_SET, .least = sizeof(mail_access_set), .entry = &mail_access_set_entry,
     .fold = inbox_view_access_book_thunk_access_set},
    {.kind = MAIL_THREAD_ERASED, .least = sizeof(mail_thread_erased), .entry = &mail_thread_erased_entry,
     .fold = inbox_view_access_book_thunk_thread_erased},
};

static const ev_fold inbox_view_audit_book_folds[] = {
    {.kind = MAIL_INBOX_VIEWED, .least = sizeof(mail_inbox_viewed), .entry = &mail_inbox_viewed_entry,
     .fold = inbox_view_audit_book_thunk_viewed},
};

static const ev_selector inbox_view_selectors[] = {
    {.name = "mail.inbox_roles", .offset = offsetof(inbox_view_state, roles),
     .bytes = sizeof(inbox_view_roles_book), .folds = inbox_view_roles_book_folds,
     .fold_count = sizeof inbox_view_roles_book_folds / sizeof inbox_view_roles_book_folds[0]},
    {.name = "mail.inbox_access", .offset = offsetof(inbox_view_state, access),
     .bytes = sizeof(inbox_view_access_book), .folds = inbox_view_access_book_folds,
     .fold_count = sizeof inbox_view_access_book_folds / sizeof inbox_view_access_book_folds[0]},
    {.name = "mail.inbox_audit", .offset = offsetof(inbox_view_state, audit),
     .bytes = sizeof(inbox_view_audit_book), .folds = inbox_view_audit_book_folds,
     .fold_count = sizeof inbox_view_audit_book_folds / sizeof inbox_view_audit_book_folds[0]},
};

static const ev_read inbox_view_reads[] = {
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
    {.selector = "mail.replies", .bytes = sizeof(mail_replies_book)},
    {.selector = "mail.inbox_roles", .bytes = sizeof(inbox_view_roles_book)},
    {.selector = "mail.inbox_access", .bytes = sizeof(inbox_view_access_book)},
    {.selector = "mail.inbox_audit", .bytes = sizeof(inbox_view_audit_book)},
};

const ev_module inbox_view_module = {
    .name = "mail.inbox_view",
    .handlers = inbox_view_handlers,
    .handler_count = sizeof inbox_view_handlers / sizeof inbox_view_handlers[0],
    .reads = inbox_view_reads,
    .read_count = sizeof inbox_view_reads / sizeof inbox_view_reads[0],
    .selectors = inbox_view_selectors,
    .selector_count = sizeof inbox_view_selectors / sizeof inbox_view_selectors[0],
    .state_bytes = sizeof(inbox_view_state),
    .scratch_bytes = sizeof(inbox_view_scratch),
};

const mail_messages_book *inbox_view_read_messages(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_messages_book));
}

const mail_replies_book *inbox_view_read_replies(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mail_replies_book));
}

const inbox_view_roles_book *inbox_view_read_roles(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(inbox_view_roles_book));
}

const inbox_view_access_book *inbox_view_read_access(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(inbox_view_access_book));
}

const inbox_view_audit_book *inbox_view_read_audit(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(inbox_view_audit_book));
}

unsigned char *inbox_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MAIL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *inbox_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MAIL_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool inbox_view_emit_io_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, MAIL_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
