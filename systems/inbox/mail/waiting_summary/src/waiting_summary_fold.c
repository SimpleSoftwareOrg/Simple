#include "systems/inbox/mail/waiting_summary/src/waiting_summary_internal.h"

void waiting_summary_book_on_summary(void *state, const ev_head *head, const mail_waiting_summary *event) {
    waiting_summary_state *holder = state;
    (void)head;
    if (holder == NULL || event == NULL) return;
    holder->book.emitted = *event;
    holder->book.emitted_once = 1U;
}

void waiting_summary_book_on_started(void *state, const ev_head *head, const ev_started *event) {
    waiting_summary_state *holder = state;
    (void)head;
    (void)event;
    if (holder == NULL) return;
    holder->book.emitted_once = 0U;
}
