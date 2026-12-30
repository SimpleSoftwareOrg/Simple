#include <stddef.h>
#include <string.h>

#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"


static void sources_setup_thunk_call_asked(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    sources_setup_on_call_asked(view, head, &event, out);
}

static void sources_setup_roles_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    sources_setup_roles_on_added(state, head, &event, tail);
}

static void sources_setup_roles_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    sources_setup_roles_on_named(state, head, &event, tail);
}

static void sources_setup_roles_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    sources_setup_roles_on_email_set(state, head, &event, tail);
}

static void sources_setup_roles_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    sources_setup_roles_on_removed(state, head, &event);
}

static void sources_setup_roles_thunk_owners(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    sources_setup_roles_on_owners(state, head, &event, tail);
}

static void sources_setup_audit_thunk_viewed(void *state, const ev_head *head, const unsigned char *payload) {
    sources_setup_viewed event;
    memcpy(&event, payload, sizeof event);
    sources_setup_audit_on_viewed(state, head, &event);
}

static void sources_setup_config_thunk_enabled(void *state, const ev_head *head, const unsigned char *payload) {
    sources_source_enabled_set event;
    memcpy(&event, payload, sizeof event);
    sources_setup_config_on_enabled(state, head, &event);
}

static void sources_setup_config_thunk_submit(void *state, const ev_head *head, const unsigned char *payload) {
    sources_submit_settings event;
    memcpy(&event, payload, sizeof event);
    sources_setup_config_on_submit(state, head, &event);
}

static const ev_emit sources_setup_call_asked_emits[] = {
    {.kind = SOURCES_SOURCE_ENABLED_SET, .most = 1, .entry = &sources_source_enabled_set_entry},
    {.kind = SOURCES_SETTINGS_SET, .most = 1, .entry = &sources_settings_set_entry},
    {.kind = SOURCES_REVIEWS_SETTINGS, .most = 1, .entry = &sources_reviews_settings_entry},
    {.kind = SOURCES_REVIEWS_TARGET, .most = 1, .entry = &sources_reviews_target_entry},
    {.kind = SOURCES_HOOK_SETTINGS, .most = 1, .entry = &sources_hook_settings_entry},
    {.kind = SOURCES_SUBMIT_SETTINGS, .most = 1, .entry = &sources_submit_settings_entry},
    {.kind = SOURCES_CHAT_ADDED, .most = 1, .entry = &sources_chat_added_entry},
    {.kind = SOURCES_CHAT_REMOVED, .most = 1, .entry = &sources_chat_removed_entry},
    {.kind = SOURCES_SETUP_VIEWED, .most = 1, .entry = &sources_setup_viewed_entry},
    {.kind = SOURCES_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler sources_setup_handlers[] = {
    {.kind = SOURCES_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = sources_setup_thunk_call_asked, .emits = sources_setup_call_asked_emits,
     .emit_count = sizeof sources_setup_call_asked_emits / sizeof sources_setup_call_asked_emits[0]},
};

static const ev_fold sources_setup_roles_folds[] = {
    {.kind = INBOX_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = sources_setup_roles_thunk_added},
    {.kind = INBOX_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .fold = sources_setup_roles_thunk_named},
    {.kind = INBOX_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = sources_setup_roles_thunk_email_set},
    {.kind = INBOX_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = sources_setup_roles_thunk_removed},
    {.kind = INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded),
     .entry = &people_owners_seeded_entry, .fold = sources_setup_roles_thunk_owners},
};

static const ev_fold sources_setup_audit_folds[] = {
    {.kind = SOURCES_SETUP_VIEWED, .least = sizeof(sources_setup_viewed), .entry = &sources_setup_viewed_entry,
     .fold = sources_setup_audit_thunk_viewed},
};

static const ev_fold sources_setup_config_folds[] = {
    {.kind = SOURCES_SOURCE_ENABLED_SET, .least = sizeof(sources_source_enabled_set),
     .entry = &sources_source_enabled_set_entry, .fold = sources_setup_config_thunk_enabled},
    {.kind = SOURCES_SUBMIT_SETTINGS, .least = sizeof(sources_submit_settings),
     .entry = &sources_submit_settings_entry, .fold = sources_setup_config_thunk_submit},
};

static const ev_selector sources_setup_selectors[] = {
    {.name = "sources.setup_roles", .offset = offsetof(sources_setup_state, roles),
     .bytes = sizeof(sources_setup_roles_book), .folds = sources_setup_roles_folds,
     .fold_count = sizeof sources_setup_roles_folds / sizeof sources_setup_roles_folds[0]},
    {.name = "sources.setup_audit", .offset = offsetof(sources_setup_state, audit),
     .bytes = sizeof(sources_setup_audit_book), .folds = sources_setup_audit_folds,
     .fold_count = sizeof sources_setup_audit_folds / sizeof sources_setup_audit_folds[0]},
    {.name = "sources.setup_config", .offset = offsetof(sources_setup_state, config),
     .bytes = sizeof(sources_setup_config_book), .folds = sources_setup_config_folds,
     .fold_count = sizeof sources_setup_config_folds / sizeof sources_setup_config_folds[0]},
};

static const ev_read sources_setup_reads[] = {
    {.selector = "sources.telegram_in", .bytes = sizeof(telegram_in_poll)},
    {.selector = "sources.reviews_in", .bytes = sizeof(reviews_in_poll)},
    {.selector = "sources.hooks_in", .bytes = sizeof(hooks_in_book)},
    {.selector = "sources.submit_ask", .bytes = sizeof(submit_ask_book)},
    {.selector = "sources.setup_roles", .bytes = sizeof(sources_setup_roles_book)},
    {.selector = "sources.setup_audit", .bytes = sizeof(sources_setup_audit_book)},
    {.selector = "sources.setup_config", .bytes = sizeof(sources_setup_config_book)},
};

const ev_module sources_setup_module = {
    .name = "sources.sources_setup",
    .handlers = sources_setup_handlers,
    .handler_count = sizeof sources_setup_handlers / sizeof sources_setup_handlers[0],
    .reads = sources_setup_reads,
    .read_count = sizeof sources_setup_reads / sizeof sources_setup_reads[0],
    .selectors = sources_setup_selectors,
    .selector_count = sizeof sources_setup_selectors / sizeof sources_setup_selectors[0],
    .state_bytes = sizeof(sources_setup_state),
    .scratch_bytes = sizeof(sources_setup_scratch),
};

const telegram_in_poll *sources_setup_read_telegram(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(telegram_in_poll));
}

const reviews_in_poll *sources_setup_read_reviews(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(reviews_in_poll));
}

const hooks_in_book *sources_setup_read_hooks(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(hooks_in_book));
}

const submit_ask_book *sources_setup_read_submit(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(submit_ask_book));
}

const sources_setup_roles_book *sources_setup_read_roles(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(sources_setup_roles_book));
}

const sources_setup_audit_book *sources_setup_read_audit(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(sources_setup_audit_book));
}

const sources_setup_config_book *sources_setup_read_config(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(sources_setup_config_book));
}

void sources_setup_emit_enabled_set(ev_out *out, const sources_source_enabled_set *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SOURCE_ENABLED_SET, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool sources_setup_emit_settings_set(ev_out *out, const sources_settings_set *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SETTINGS_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sources_setup_emit_reviews_settings(ev_out *out, const sources_reviews_settings *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEWS_SETTINGS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sources_setup_emit_reviews_target(ev_out *out, const sources_reviews_target *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEWS_TARGET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *sources_setup_emit_hook_settings(ev_out *out, const sources_hook_settings *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_HOOK_SETTINGS, SOURCES_HOOK_SETTINGS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *sources_setup_emit_submit_settings(ev_out *out, const sources_submit_settings *event,
                                                  uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_SUBMIT_SETTINGS, SOURCES_SUBMIT_SETTINGS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool sources_setup_emit_chat_added(ev_out *out, const sources_chat_change *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_CHAT_ADDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sources_setup_emit_chat_removed(ev_out *out, const sources_chat_change *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_CHAT_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void sources_setup_emit_viewed(ev_out *out, const sources_setup_viewed *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SETUP_VIEWED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

void sources_setup_emit_wake(ev_out *out, const clock_wake *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_CLOCK_WAKE, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *sources_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
