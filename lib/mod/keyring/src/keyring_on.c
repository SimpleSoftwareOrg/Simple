#include <stddef.h>

#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

static keyring_scratch *room_of(ev_out *out) {
    uint32_t bytes = 0;
    keyring_scratch *room = ev_scratch(out, &bytes);
    return bytes < sizeof *room ? NULL : room;
}

static bool read_lists(const ev_view *view, keyring_lists *lists) {
    *lists = (keyring_lists){keyring_read_keys(view), keyring_read_openers(view), keyring_read_waiting(view),
                             keyring_read_book(view), keyring_read_agreed(view), keyring_read_run(view)};
    return lists->keys != NULL && lists->openers != NULL && lists->waiting != NULL && lists->book != NULL && lists->agreed != NULL &&
           lists->run != NULL;
}

void keyring_on_opener_asked(const ev_view *view, const ev_head *head, const keyring_opener_asked *event, ev_out *out) {
    keyring_scratch *room = room_of(out);
    ev_bytes tail = {.bytes = NULL};
    keyring_lists lists;
    tail.bytes = ev_view_tail(view, &tail.len);
    if (room == NULL || !read_lists(view, &lists) || !keyring_question_good(event, tail.len)) return;
    if (keyring_waiting_open(lists.waiting) >= KEYRING_WAITING_MOST) return;
    keyring_write_asked(&room->row, head->seq, event, tail.bytes);
    if (keyring_may_add(lists.openers, &room->row)) (void)keyring_ask_act(lists.openers, head->seq, room, out);
}

void keyring_on_act_accepted(const ev_view *view, const ev_head *head, const acts_accepted *event, ev_out *out) {
    keyring_lists lists;
    uint32_t waits = 0;
    if (!read_lists(view, &lists) || !keyring_agreed_takes(lists.agreed, event)) return;
    waits = keyring_agreed_held(lists.agreed) + 1u;
    (void)clockwake_after_step(out, KEYRING_SLOT_WAKE, keyring_need_of(waits, head->time_us), lists.run->wake_s);
}

void keyring_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    keyring_scratch *room = room_of(out);
    keyring_lists lists;
    if (room == NULL || !read_lists(view, &lists)) return;
    room->agreed = *lists.agreed;
    keyring_agreed_on_tick(&room->agreed, head, event);
    (void)keyring_do_one(&lists, room, head, out);
    (void)clockwake_after_tick(out, KEYRING_SLOT_WAKE, keyring_need(&room->agreed, head->time_us), event);
}

static keyring_leaver leaver_in(const keyring_run *run, uint32_t openers) {
    keyring_leaver worst = {.since_seq = run->locked_seq};
    for (uint16_t opener = 1; opener <= KEYRING_OPENERS_MOST; opener++) {
        uint8_t why = run->left[opener - 1u];
        if ((openers & keyring_bit(opener)) == 0u || why == KEYRING_REPLACED || why <= worst.why) continue;
        worst.opener = opener;
        worst.why = why;
    }
    return worst;
}

void keyring_on_book_locked(const ev_view *view, const ev_head *head, const keyring_book_locked *event, ev_out *out) {
    keyring_present present;
    keyring_leaver leaver;
    keyring_book after;
    keyring_run run;
    keyring_lists lists;
    if (!read_lists(view, &lists) || !keyring_book_takes(lists.book, event)) return;
    present = keyring_present_in(lists.openers);
    leaver = leaver_in(lists.run, event->openers & ~present.openers);
    if (leaver.why != 0u && !keyring_say_stale(lists.keys, &leaver, out)) return;
    after = *lists.book;
    run = *lists.run;
    keyring_book_on_locked(&after, head, event);
    keyring_run_on_locked(&run, head, event);
    lists.book = &after;
    lists.run = &run;
    if (after.openers == present.openers || after.number < run.wanted_number) return;
    (void)keyring_want_lock(&lists, &present, run.wanted_why, out);
}

void keyring_on_book_not_locked(const ev_view *view, const ev_head *head, const keyring_book_not_locked *event, ev_out *out) {
    keyring_present present;
    keyring_lists lists;
    (void)head;
    if (!read_lists(view, &lists) || !keyring_refused_as_old(lists.run, event) || lists.run->tries >= KEYRING_TRIES_MOST) return;
    if (keyring_lock_of(lists.openers, lists.book, lists.run) != KEYRING_LOCK_WAITS) return;
    present = keyring_present_in(lists.openers);
    (void)keyring_want_lock(&lists, &present, lists.run->wanted_why, out);
}

void keyring_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    keyring_present present;
    keyring_run run;
    keyring_lists lists;
    if (!read_lists(view, &lists)) return;
    run = *lists.run;
    keyring_run_on_started(&run, head, event);
    lists.run = &run;
    present = keyring_present_in(lists.openers);
    if (keyring_lock_of(lists.openers, lists.book, &run) == KEYRING_LOCK_WAITS) {
        (void)keyring_want_lock(&lists, &present, run.wanted_why, out);
    }
    (void)clockwake_after_start(out, KEYRING_SLOT_WAKE, keyring_need(lists.agreed, head->time_us));
}
