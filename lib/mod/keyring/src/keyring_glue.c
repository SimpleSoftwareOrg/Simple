#include <stddef.h>
#include <string.h>

#include "lib/mod/keyring/src/keyring_glue.h"

#if defined(enum) || defined(row) || defined(return) || defined(ev_view_state) || defined(view) || defined(sizeof)
#error "a macro changes the read accessors"
#endif

static void keyring_thunk_opener_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    keyring_opener_asked event;
    memcpy(&event, payload, sizeof event);
    keyring_on_opener_asked(view, head, &event, out);
}

static void keyring_thunk_act_accepted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    keyring_on_act_accepted(view, head, &event, out);
}

static void keyring_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    keyring_on_tick(view, head, &event, out);
}

static void keyring_thunk_book_locked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    keyring_book_locked event;
    memcpy(&event, payload, sizeof event);
    keyring_on_book_locked(view, head, &event, out);
}

static void keyring_thunk_book_not_locked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    keyring_book_not_locked event;
    memcpy(&event, payload, sizeof event);
    keyring_on_book_not_locked(view, head, &event, out);
}

static void keyring_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    keyring_on_started(view, head, &event, out);
}

static void keyring_keys_thunk_key_changed(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_key_changed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keyring_keys_on_key_changed(state, head, &event, tail);
}

static void keyring_keys_thunk_key_used(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_key_used event;
    memcpy(&event, payload, sizeof event);
    keyring_keys_on_key_used(state, head, &event);
}

static void keyring_keys_thunk_key_stale(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_key_stale event;
    memcpy(&event, payload, sizeof event);
    keyring_keys_on_key_stale(state, head, &event);
}

static void keyring_keys_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_removed event;
    memcpy(&event, payload, sizeof event);
    keyring_keys_on_removed(state, head, &event);
}

static void keyring_keys_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_locked event;
    memcpy(&event, payload, sizeof event);
    keyring_keys_on_locked(state, head, &event);
}

static void keyring_keys_thunk_copied(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_copied event;
    memcpy(&event, payload, sizeof event);
    keyring_keys_on_copied(state, head, &event);
}

static void keyring_openers_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keyring_openers_on_added(state, head, &event, tail);
}

static void keyring_openers_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_removed event;
    memcpy(&event, payload, sizeof event);
    keyring_openers_on_removed(state, head, &event);
}

static void keyring_waiting_thunk_opener_asked(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keyring_waiting_on_opener_asked(state, head, &event, tail);
}

static void keyring_waiting_thunk_act_asked(void *state, const ev_head *head, const unsigned char *payload) {
    acts_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keyring_waiting_on_act_asked(state, head, &event, tail);
}

static void keyring_waiting_thunk_act_ended(void *state, const ev_head *head, const unsigned char *payload) {
    acts_ended event;
    memcpy(&event, payload, sizeof event);
    keyring_waiting_on_act_ended(state, head, &event);
}

static void keyring_book_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_locked event;
    memcpy(&event, payload, sizeof event);
    keyring_book_on_locked(state, head, &event);
}

static void keyring_book_thunk_copied(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_copied event;
    memcpy(&event, payload, sizeof event);
    keyring_book_on_copied(state, head, &event);
}

static void keyring_agreed_thunk_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    keyring_agreed_on_accepted(state, head, &event);
}

static void keyring_agreed_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    acts_ended event;
    memcpy(&event, payload, sizeof event);
    keyring_agreed_on_ended(state, head, &event);
}

static void keyring_agreed_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    keyring_agreed_on_tick(state, head, &event);
}

static void keyring_run_thunk_lock_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_lock_wanted event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_lock_wanted(state, head, &event);
}

static void keyring_run_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_locked event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_locked(state, head, &event);
}

static void keyring_run_thunk_not_locked(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_book_not_locked event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_not_locked(state, head, &event);
}

static void keyring_run_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keyring_run_on_added(state, head, &event, tail);
}

static void keyring_run_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_removed event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_removed(state, head, &event);
}

static void keyring_run_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_tick(state, head, &event);
}

static void keyring_run_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_wake(state, head, &event);
}

static void keyring_run_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    keyring_run_on_started(state, head, &event);
}

static const ev_entry *const keyring_slots[] = {
    &keyring_key_changed_entry, &keyring_key_used_entry, &keyring_key_stale_entry,
    &keyring_opener_asked_entry, &keyring_opener_added_entry, &keyring_opener_removed_entry,
    &keyring_book_lock_wanted_entry, &keyring_book_locked_entry, &keyring_book_not_locked_entry,
    &keyring_book_copied_entry, &acts_asked_entry, &acts_ended_entry,
    &acts_accepted_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit keyring_opener_asked_emits[] = {
    {.kind = KEYRING_SLOT_ACT_ASKED, .most = 1, .entry = &acts_asked_entry},
};

static const ev_emit keyring_act_accepted_emits[] = {
    {.kind = KEYRING_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit keyring_tick_emits[] = {
    {.kind = KEYRING_SLOT_OPENER_ADDED, .most = 1, .entry = &keyring_opener_added_entry},
    {.kind = KEYRING_SLOT_OPENER_REMOVED, .most = 1, .entry = &keyring_opener_removed_entry},
    {.kind = KEYRING_SLOT_KEY_STALE, .most = KEYRING_KEYS_MOST, .entry = &keyring_key_stale_entry},
    {.kind = KEYRING_SLOT_BOOK_LOCK_WANTED, .most = 1, .entry = &keyring_book_lock_wanted_entry},
    {.kind = KEYRING_SLOT_ACT_ENDED, .most = 1, .entry = &acts_ended_entry},
    {.kind = KEYRING_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit keyring_book_locked_emits[] = {
    {.kind = KEYRING_SLOT_KEY_STALE, .most = KEYRING_KEYS_MOST, .entry = &keyring_key_stale_entry},
    {.kind = KEYRING_SLOT_BOOK_LOCK_WANTED, .most = 1, .entry = &keyring_book_lock_wanted_entry},
};

static const ev_emit keyring_book_not_locked_emits[] = {
    {.kind = KEYRING_SLOT_BOOK_LOCK_WANTED, .most = 1, .entry = &keyring_book_lock_wanted_entry},
};

static const ev_emit keyring_started_emits[] = {
    {.kind = KEYRING_SLOT_BOOK_LOCK_WANTED, .most = 1, .entry = &keyring_book_lock_wanted_entry},
    {.kind = KEYRING_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler keyring_handlers[] = {
    {.kind = KEYRING_SLOT_OPENER_ASKED, .least = sizeof(keyring_opener_asked), .entry = &keyring_opener_asked_entry,
     .handle = keyring_thunk_opener_asked, .emits = keyring_opener_asked_emits,
     .emit_count = sizeof keyring_opener_asked_emits / sizeof keyring_opener_asked_emits[0]},
    {.kind = KEYRING_SLOT_ACT_ACCEPTED, .least = sizeof(acts_accepted), .entry = &acts_accepted_entry,
     .handle = keyring_thunk_act_accepted, .emits = keyring_act_accepted_emits,
     .emit_count = sizeof keyring_act_accepted_emits / sizeof keyring_act_accepted_emits[0]},
    {.kind = KEYRING_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = keyring_thunk_tick, .emits = keyring_tick_emits,
     .emit_count = sizeof keyring_tick_emits / sizeof keyring_tick_emits[0]},
    {.kind = KEYRING_SLOT_BOOK_LOCKED, .least = sizeof(keyring_book_locked), .entry = &keyring_book_locked_entry,
     .handle = keyring_thunk_book_locked, .emits = keyring_book_locked_emits,
     .emit_count = sizeof keyring_book_locked_emits / sizeof keyring_book_locked_emits[0]},
    {.kind = KEYRING_SLOT_BOOK_NOT_LOCKED, .least = sizeof(keyring_book_not_locked), .entry = &keyring_book_not_locked_entry,
     .handle = keyring_thunk_book_not_locked, .emits = keyring_book_not_locked_emits,
     .emit_count = sizeof keyring_book_not_locked_emits / sizeof keyring_book_not_locked_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = keyring_thunk_started, .emits = keyring_started_emits,
     .emit_count = sizeof keyring_started_emits / sizeof keyring_started_emits[0]},
};

static const ev_fold keyring_keys_folds[] = {
    {.kind = KEYRING_SLOT_KEY_CHANGED, .least = sizeof(keyring_key_changed), .entry = &keyring_key_changed_entry,
     .fold = keyring_keys_thunk_key_changed},
    {.kind = KEYRING_SLOT_KEY_USED, .least = sizeof(keyring_key_used), .entry = &keyring_key_used_entry,
     .fold = keyring_keys_thunk_key_used},
    {.kind = KEYRING_SLOT_KEY_STALE, .least = sizeof(keyring_key_stale), .entry = &keyring_key_stale_entry,
     .fold = keyring_keys_thunk_key_stale},
    {.kind = KEYRING_SLOT_OPENER_REMOVED, .least = sizeof(keyring_opener_removed), .entry = &keyring_opener_removed_entry,
     .fold = keyring_keys_thunk_removed},
    {.kind = KEYRING_SLOT_BOOK_LOCKED, .least = sizeof(keyring_book_locked), .entry = &keyring_book_locked_entry,
     .fold = keyring_keys_thunk_locked},
    {.kind = KEYRING_SLOT_BOOK_COPIED, .least = sizeof(keyring_book_copied), .entry = &keyring_book_copied_entry,
     .fold = keyring_keys_thunk_copied},
};

static const ev_fold keyring_openers_folds[] = {
    {.kind = KEYRING_SLOT_OPENER_ADDED, .least = sizeof(keyring_opener_added), .entry = &keyring_opener_added_entry,
     .fold = keyring_openers_thunk_added},
    {.kind = KEYRING_SLOT_OPENER_REMOVED, .least = sizeof(keyring_opener_removed), .entry = &keyring_opener_removed_entry,
     .fold = keyring_openers_thunk_removed},
};

static const ev_fold keyring_waiting_folds[] = {
    {.kind = KEYRING_SLOT_OPENER_ASKED, .least = sizeof(keyring_opener_asked), .entry = &keyring_opener_asked_entry,
     .fold = keyring_waiting_thunk_opener_asked},
    {.kind = KEYRING_SLOT_ACT_ASKED, .least = sizeof(acts_asked), .entry = &acts_asked_entry,
     .fold = keyring_waiting_thunk_act_asked},
    {.kind = KEYRING_SLOT_ACT_ENDED, .least = sizeof(acts_ended), .entry = &acts_ended_entry,
     .fold = keyring_waiting_thunk_act_ended},
};

static const ev_fold keyring_book_folds[] = {
    {.kind = KEYRING_SLOT_BOOK_LOCKED, .least = sizeof(keyring_book_locked), .entry = &keyring_book_locked_entry,
     .fold = keyring_book_thunk_locked},
    {.kind = KEYRING_SLOT_BOOK_COPIED, .least = sizeof(keyring_book_copied), .entry = &keyring_book_copied_entry,
     .fold = keyring_book_thunk_copied},
};

static const ev_fold keyring_agreed_folds[] = {
    {.kind = KEYRING_SLOT_ACT_ACCEPTED, .least = sizeof(acts_accepted), .entry = &acts_accepted_entry,
     .fold = keyring_agreed_thunk_accepted},
    {.kind = KEYRING_SLOT_ACT_ENDED, .least = sizeof(acts_ended), .entry = &acts_ended_entry,
     .fold = keyring_agreed_thunk_ended},
    {.kind = KEYRING_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = keyring_agreed_thunk_tick},
};

static const ev_fold keyring_run_folds[] = {
    {.kind = KEYRING_SLOT_BOOK_LOCK_WANTED, .least = sizeof(keyring_book_lock_wanted), .entry = &keyring_book_lock_wanted_entry,
     .fold = keyring_run_thunk_lock_wanted},
    {.kind = KEYRING_SLOT_BOOK_LOCKED, .least = sizeof(keyring_book_locked), .entry = &keyring_book_locked_entry,
     .fold = keyring_run_thunk_locked},
    {.kind = KEYRING_SLOT_BOOK_NOT_LOCKED, .least = sizeof(keyring_book_not_locked), .entry = &keyring_book_not_locked_entry,
     .fold = keyring_run_thunk_not_locked},
    {.kind = KEYRING_SLOT_OPENER_ADDED, .least = sizeof(keyring_opener_added), .entry = &keyring_opener_added_entry,
     .fold = keyring_run_thunk_added},
    {.kind = KEYRING_SLOT_OPENER_REMOVED, .least = sizeof(keyring_opener_removed), .entry = &keyring_opener_removed_entry,
     .fold = keyring_run_thunk_removed},
    {.kind = KEYRING_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = keyring_run_thunk_tick},
    {.kind = KEYRING_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = keyring_run_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = keyring_run_thunk_started},
};

static const ev_selector keyring_selectors[] = {
    {.name = "keyring.keys", .offset = offsetof(keyring_state, keys), .bytes = sizeof(keyring_keys),
     .folds = keyring_keys_folds, .fold_count = sizeof keyring_keys_folds / sizeof keyring_keys_folds[0]},
    {.name = "keyring.openers", .offset = offsetof(keyring_state, openers), .bytes = sizeof(keyring_openers),
     .folds = keyring_openers_folds, .fold_count = sizeof keyring_openers_folds / sizeof keyring_openers_folds[0]},
    {.name = "keyring.waiting", .offset = offsetof(keyring_state, waiting), .bytes = sizeof(keyring_waiting),
     .folds = keyring_waiting_folds, .fold_count = sizeof keyring_waiting_folds / sizeof keyring_waiting_folds[0]},
    {.name = "keyring.book", .offset = offsetof(keyring_state, book), .bytes = sizeof(keyring_book),
     .folds = keyring_book_folds, .fold_count = sizeof keyring_book_folds / sizeof keyring_book_folds[0]},
    {.name = "keyring.agreed", .offset = offsetof(keyring_state, agreed), .bytes = sizeof(keyring_agreed),
     .folds = keyring_agreed_folds, .fold_count = sizeof keyring_agreed_folds / sizeof keyring_agreed_folds[0]},
    {.name = "keyring.run", .offset = offsetof(keyring_state, run), .bytes = sizeof(keyring_run),
     .folds = keyring_run_folds, .fold_count = sizeof keyring_run_folds / sizeof keyring_run_folds[0]},
    {.name = "keyring.choice", .offset = offsetof(keyring_state, choice), .bytes = sizeof(keyring_choice)},
};

static const ev_read keyring_reads[] = {
    {.selector = "keyring.keys", .bytes = sizeof(keyring_keys)},
    {.selector = "keyring.openers", .bytes = sizeof(keyring_openers)},
    {.selector = "keyring.waiting", .bytes = sizeof(keyring_waiting)},
    {.selector = "keyring.book", .bytes = sizeof(keyring_book)},
    {.selector = "keyring.agreed", .bytes = sizeof(keyring_agreed)},
    {.selector = "keyring.run", .bytes = sizeof(keyring_run)},
};

const ev_module keyring_module = {
    .name = "keyring.ring",
    .handlers = keyring_handlers,
    .handler_count = sizeof keyring_handlers / sizeof keyring_handlers[0],
    .reads = keyring_reads,
    .read_count = sizeof keyring_reads / sizeof keyring_reads[0],
    .selectors = keyring_selectors,
    .selector_count = sizeof keyring_selectors / sizeof keyring_selectors[0],
    .slots = keyring_slots,
    .slot_count = sizeof keyring_slots / sizeof keyring_slots[0],
    .state_bytes = sizeof(keyring_state),
    .scratch_bytes = sizeof(keyring_scratch),
};

const keyring_keys *keyring_read_keys(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(keyring_keys));
}

const keyring_openers *keyring_read_openers(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(keyring_openers));
}

const keyring_waiting *keyring_read_waiting(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(keyring_waiting));
}

const keyring_book *keyring_read_book(const ev_view *view) {
    enum { row = 3 };
    return ev_view_state(view, row, sizeof(keyring_book));
}

const keyring_agreed *keyring_read_agreed(const ev_view *view) {
    enum { row = 4 };
    return ev_view_state(view, row, sizeof(keyring_agreed));
}

const keyring_run *keyring_read_run(const ev_view *view) {
    enum { row = 5 };
    return ev_view_state(view, row, sizeof(keyring_run));
}

unsigned char *keyring_emit_act_asked(ev_out *out, const acts_asked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KEYRING_SLOT_ACT_ASKED, KEYRING_ACT_ASKED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *keyring_emit_opener_added(ev_out *out, const keyring_opener_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KEYRING_SLOT_OPENER_ADDED, KEYRING_OPENER_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool keyring_emit_opener_removed(ev_out *out, const keyring_opener_removed *event) {
    unsigned char *payload = ev_reserve(out, KEYRING_SLOT_OPENER_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool keyring_emit_key_stale(ev_out *out, const keyring_key_stale *event) {
    unsigned char *payload = ev_reserve(out, KEYRING_SLOT_KEY_STALE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool keyring_emit_lock_wanted(ev_out *out, const keyring_book_lock_wanted *event) {
    unsigned char *payload = ev_reserve(out, KEYRING_SLOT_BOOK_LOCK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool keyring_emit_act_ended(ev_out *out, const acts_ended *event) {
    unsigned char *payload = ev_reserve(out, KEYRING_SLOT_ACT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
