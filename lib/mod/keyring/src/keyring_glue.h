#ifndef LIB_MOD_KEYRING_SRC_KEYRING_GLUE_H
#define LIB_MOD_KEYRING_SRC_KEYRING_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/keyring/keyring.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    KEYRING_SLOT_KEY_CHANGED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    KEYRING_SLOT_KEY_USED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    KEYRING_SLOT_KEY_STALE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    KEYRING_SLOT_OPENER_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    KEYRING_SLOT_OPENER_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    KEYRING_SLOT_OPENER_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    KEYRING_SLOT_BOOK_LOCK_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    KEYRING_SLOT_BOOK_LOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    KEYRING_SLOT_BOOK_NOT_LOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    KEYRING_SLOT_BOOK_COPIED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    KEYRING_SLOT_ACT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    KEYRING_SLOT_ACT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    KEYRING_SLOT_ACT_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    KEYRING_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    KEYRING_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14
};

enum { KEYRING_ACT_ASKED_BYTES = sizeof(acts_asked), KEYRING_OPENER_ADDED_BYTES = sizeof(keyring_opener_added) };

enum {
    KEYRING_READ_KEYS = 0,
    KEYRING_READ_OPENERS = 1,
    KEYRING_READ_WAITING = 2,
    KEYRING_READ_BOOK = 3,
    KEYRING_READ_AGREED = 4,
    KEYRING_READ_RUN = 5
};

__attribute__((warn_unused_result)) const keyring_keys *keyring_read_keys(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_openers *keyring_read_openers(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_waiting *keyring_read_waiting(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_book *keyring_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_agreed *keyring_read_agreed(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_run *keyring_read_run(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *keyring_emit_act_asked(ev_out *out, const acts_asked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *keyring_emit_opener_added(ev_out *out, const keyring_opener_added *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool keyring_emit_opener_removed(ev_out *out, const keyring_opener_removed *event);
__attribute__((warn_unused_result)) bool keyring_emit_key_stale(ev_out *out, const keyring_key_stale *event);
__attribute__((warn_unused_result)) bool keyring_emit_lock_wanted(ev_out *out, const keyring_book_lock_wanted *event);
__attribute__((warn_unused_result)) bool keyring_emit_act_ended(ev_out *out, const acts_ended *event);

void keyring_on_opener_asked(const ev_view *view, const ev_head *head, const keyring_opener_asked *event, ev_out *out);
void keyring_on_act_accepted(const ev_view *view, const ev_head *head, const acts_accepted *event, ev_out *out);
void keyring_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void keyring_on_book_locked(const ev_view *view, const ev_head *head, const keyring_book_locked *event, ev_out *out);
void keyring_on_book_not_locked(const ev_view *view, const ev_head *head, const keyring_book_not_locked *event, ev_out *out);
void keyring_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void keyring_keys_on_key_changed(keyring_keys *state, const ev_head *head, const keyring_key_changed *event, ev_bytes tail);
void keyring_keys_on_key_used(keyring_keys *state, const ev_head *head, const keyring_key_used *event);
void keyring_keys_on_key_stale(keyring_keys *state, const ev_head *head, const keyring_key_stale *event);
void keyring_keys_on_removed(keyring_keys *state, const ev_head *head, const keyring_opener_removed *event);
void keyring_keys_on_locked(keyring_keys *state, const ev_head *head, const keyring_book_locked *event);
void keyring_keys_on_copied(keyring_keys *state, const ev_head *head, const keyring_book_copied *event);

void keyring_openers_on_added(keyring_openers *state, const ev_head *head, const keyring_opener_added *event, ev_bytes tail);
void keyring_openers_on_removed(keyring_openers *state, const ev_head *head, const keyring_opener_removed *event);

void keyring_waiting_on_opener_asked(keyring_waiting *state, const ev_head *head, const keyring_opener_asked *event, ev_bytes tail);
void keyring_waiting_on_act_asked(keyring_waiting *state, const ev_head *head, const acts_asked *event, ev_bytes tail);
void keyring_waiting_on_act_ended(keyring_waiting *state, const ev_head *head, const acts_ended *event);

void keyring_book_on_locked(keyring_book *state, const ev_head *head, const keyring_book_locked *event);
void keyring_book_on_copied(keyring_book *state, const ev_head *head, const keyring_book_copied *event);

void keyring_agreed_on_accepted(keyring_agreed *state, const ev_head *head, const acts_accepted *event);
void keyring_agreed_on_ended(keyring_agreed *state, const ev_head *head, const acts_ended *event);
void keyring_agreed_on_tick(keyring_agreed *state, const ev_head *head, const clock_tick *event);

void keyring_run_on_lock_wanted(keyring_run *state, const ev_head *head, const keyring_book_lock_wanted *event);
void keyring_run_on_locked(keyring_run *state, const ev_head *head, const keyring_book_locked *event);
void keyring_run_on_not_locked(keyring_run *state, const ev_head *head, const keyring_book_not_locked *event);
void keyring_run_on_added(keyring_run *state, const ev_head *head, const keyring_opener_added *event, ev_bytes tail);
void keyring_run_on_removed(keyring_run *state, const ev_head *head, const keyring_opener_removed *event);
void keyring_run_on_tick(keyring_run *state, const ev_head *head, const clock_tick *event);
void keyring_run_on_wake(keyring_run *state, const ev_head *head, const clock_wake *event);
void keyring_run_on_started(keyring_run *state, const ev_head *head, const ev_started *event);

#endif
