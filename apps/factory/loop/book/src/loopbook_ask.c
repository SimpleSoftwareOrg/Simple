#include "apps/factory/loop/book/src/loopbook_ask.h"

#include "apps/factory/loop/read/looptext.h"

bool loopbook_is_open(const loopbook_ticket *ticket) {
    return ticket->open_run != 0 && ticket->open_run == ticket->run;
}

static bool loopbook_keep(char *into, size_t capacity, core_str_t text) {
    return text.ptr == NULL || looptext_copy(into, capacity, text);
}

bool loopbook_take_names(loopbook_ticket *ticket, const loopevent *event) {
    return loopbook_keep(ticket->digest, sizeof ticket->digest, event->text[LOOPEVENT_DIGEST])
           && loopbook_keep(ticket->tree, sizeof ticket->tree, event->text[LOOPEVENT_TREE])
           && loopbook_keep(ticket->base, sizeof ticket->base, event->text[LOOPEVENT_BASE])
           && loopbook_keep(ticket->head, sizeof ticket->head, event->text[LOOPEVENT_HEAD]);
}

static void loopbook_asks(loopbook_ticket *ticket, const loopevent *event) {
    const bool same = loopbook_is_open(ticket) && looptext_is(event->text[LOOPEVENT_DIGEST], ticket->digest);
    if (!same) ticket->since = event->when;
    ticket->read = false;
}

static void loopbook_close(loopbook_ticket *ticket) {
    ticket->open_run = 0;
    ticket->kept = false;
}

void loopbook_answers(loopbook_ticket *ticket, const loopevent *event) {
    const bool by_reader = event->what == LOOPEVENT_NO && event->text[LOOPEVENT_DIGEST].len > 0;
    if (event->what == LOOPEVENT_ASKED_READING) loopbook_asks(ticket, event);
    if (event->what == LOOPEVENT_ASKED_READING || by_reader) loopbook_close(ticket);
}

bool loopbook_beside(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    loopbook_asks(ticket, event);
    ticket->open_run = event->number[LOOPEVENT_RUN];
    ticket->readers = event->number[LOOPEVENT_READERS] > 0 ? event->number[LOOPEVENT_READERS] : 1;
    ticket->kept = false;
    return loopbook_take_names(ticket, event);
}

bool loopbook_kept(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    ticket->kept = ticket->open_run == event->number[LOOPEVENT_RUN];
    return true;
}

bool loopbook_taken_back(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    if (ticket->open_run == event->number[LOOPEVENT_RUN]) loopbook_close(ticket);
    return true;
}
