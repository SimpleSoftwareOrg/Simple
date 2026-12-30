#include <string.h>

#include "lib/mod/advicebook/catalog/src/advicebook_inner.h"

static void count_one(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static void count_asking(advicebook_book *book, advicebook_asking asking) {
    if (asking == ADVICEBOOK_TOO_MANY_OPEN || asking == ADVICEBOOK_BOOK_FULL) count_one(&book->dropped);
    if (asking >= ADVICEBOOK_BAD_TEXT) count_one(&book->refused);
}

static advicebook_entry *entry_of(advicebook_book *book, uint64_t number) {
    const advicebook_entry *entry = advicebook_find(book, number);
    return entry == NULL ? NULL : &book->entries[entry - book->entries];
}

advicebook_made advicebook_made_of(const advicebook_found *event, ev_bytes tail, uint64_t number) {
    return (advicebook_made){.number = number, .digest = advicebook_digest(&event->figures, tail), .figures = event->figures};
}

void advicebook_book_on_found(advicebook_book *book, const ev_head *head, const advicebook_found *event, ev_bytes tail) {
    count_asking(book, advicebook_may_ask(book, event, tail, head->time_us));
}

static advicebook_asking judge_made(const advicebook_book *book, const advicebook_question *question, const advicebook_made *event,
                                    ev_bytes tail) {
    advicebook_asking checked = advicebook_check(&event->figures, tail);
    if (checked != ADVICEBOOK_IS_NEW) return checked;
    if (event->number == 0 || event->digest == 0 || advicebook_find(book, event->number) != NULL) return ADVICEBOOK_BAD_FIGURES;
    return advicebook_judge(book, question);
}

void advicebook_book_on_made(advicebook_book *book, const ev_head *head, const advicebook_made *event, ev_bytes tail) {
    const advicebook_question question = {.digest = event->digest, .time_us = head->time_us};
    advicebook_asking asking = judge_made(book, &question, event, tail);
    advicebook_entry *entry;
    count_asking(book, asking);
    if (asking != ADVICEBOOK_IS_NEW) return;
    entry = &book->entries[advicebook_place(book, &question)];
    memset(entry, 0, sizeof *entry);
    entry->made = *event;
    entry->state = ADVICEBOOK_OPEN;
    memcpy(entry->text, tail.bytes, tail.len);
}

void advicebook_book_on_answered(advicebook_book *book, const ev_head *head, const advicebook_answered *event) {
    advicebook_entry *entry = entry_of(book, event->number);
    if (entry == NULL || advicebook_may_answer(book, event, head->time_us) != ADVICEBOOK_TAKEN) {
        count_one(&book->refused);
        return;
    }
    entry->state = event->answer;
    entry->person = event->person;
    entry->answered_us = head->time_us;
}

void advicebook_book_on_gone(advicebook_book *book, const ev_head *head, const advicebook_gone *event) {
    advicebook_entry *entry = entry_of(book, event->number);
    (void)head;
    if (entry == NULL || advicebook_may_go(book, event) != ADVICEBOOK_TAKEN) {
        count_one(&book->refused);
        return;
    }
    memset(entry, 0, sizeof *entry);
}
