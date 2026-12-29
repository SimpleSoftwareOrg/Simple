#include <string.h>

#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

static bool refused(screenbook_book *book, screenbook_answer answer) {
    if (answer == SCREENBOOK_TAKEN) return false;
    if (book->refused < UINT32_MAX) book->refused++;
    return true;
}

static int64_t time_of(const ev_head *head) {
    return ev_time_known(head) ? head->time_us : 0;
}

static void note_number(screenbook_book *book, uint32_t number) {
    if (number > book->last_number) book->last_number = number;
}

static void put_version(screenbook_book *book, uint32_t place, const screenbook_version *version, const screenbook_parts *parts) {
    screenbook_version *held = &book->versions[place];
    *held = *version;
    held->name_bytes = parts->name.len & UINT8_MAX;
    held->reason_bytes = parts->reason.len & UINT8_MAX;
    held->text_bytes = parts->text.len & UINT16_MAX;
    memcpy(held->name, parts->name.ptr, held->name_bytes);
    if (held->reason_bytes != 0) memcpy(held->reason, parts->reason.ptr, held->reason_bytes);
    held->text_at = book->store_used;
    memcpy(book->store + held->text_at, parts->text.ptr, held->text_bytes);
    book->store_used += held->text_bytes;
}

void screenbook_book_on_tried(screenbook_book *book, const ev_head *head, const screenbook_tried *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, event->text_bytes, event->kind};
    screenbook_parts parts;
    if (event->kind > SCREENBOOK_KIND_LAST) note_number(book, event->number);
    if (refused(book, screenbook_may_try(book, event, tail)) || !screenbook_split(tail, &sizes, &parts)) return;
    note_number(book, event->number);
    uint32_t leaving = screenbook_version_place(book, screenbook_try_that_leaves(book));
    if (leaving != SCREENBOOK_VERSIONS) screenbook_clear(book, leaving);
    uint32_t place = screenbook_free_place(book);
    screenbook_version version = {.standard = event->standard, .when_us = time_of(head), .number = event->number,
                                  .made_from = event->made_from, .whose = event->whose, .person = event->person,
                                  .kind = event->kind, .doer = event->doer};
    put_version(book, place, &version, &parts);
}

static void put_step(screenbook_document *document, const screenbook_step *step, core_str_t reason) {
    memmove(&document->steps[1], &document->steps[0], (SCREENBOOK_STEPS - 1) * sizeof document->steps[0]);
    document->steps[0] = *step;
    document->steps[0].before = document->current;
    document->steps[0].reason_bytes = reason.len & UINT8_MAX;
    if (reason.len != 0) memcpy(document->steps[0].reason, reason.ptr, document->steps[0].reason_bytes);
    if (document->step_count < UINT32_MAX) document->step_count++;
    document->current = step->number;
}

static screenbook_version version_kept(const screenbook_version *held, const ev_head *head, const screenbook_kept *event) {
    screenbook_version version = {.standard = event->standard, .when_us = time_of(head), .number = event->number,
                                  .made_from = event->made_from, .whose = event->whose, .person = event->person,
                                  .kind = event->kind, .doer = event->doer, .kept = true};
    if (held->number != event->number) return version;
    version.when_us = held->when_us;
    version.person = held->person;
    version.doer = held->doer;
    return version;
}

static void keep(screenbook_book *book, const ev_head *head, const screenbook_kept *event, const screenbook_parts *parts) {
    screenbook_name name = {.name = parts->name, .whose = event->whose, .kind = event->kind};
    screenbook_document *document = screenbook_open_document(book, &name);
    uint32_t place = screenbook_version_place(book, event->number);
    if (place == SCREENBOOK_VERSIONS) place = screenbook_free_place(book);
    if (document == NULL || place == SCREENBOOK_VERSIONS) return;
    screenbook_version version = version_kept(&book->versions[place], head, event);
    note_number(book, event->number);
    if (book->versions[place].number != 0) screenbook_clear(book, place);
    put_version(book, place, &version, parts);
    screenbook_step step = {.when_us = time_of(head), .number = event->number, .person = event->person, .doer = event->doer, .how = event->how};
    put_step(document, &step, parts->reason);
    document->changed_seq = head->seq;
    book->changes++;
}

void screenbook_book_on_kept(screenbook_book *book, const ev_head *head, const screenbook_kept *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, event->text_bytes, event->kind};
    screenbook_parts parts;
    if (event->kind > SCREENBOOK_KIND_LAST) note_number(book, event->number);
    if (refused(book, screenbook_may_keep(book, event, tail)) || !screenbook_split(tail, &sizes, &parts)) return;
    keep(book, head, event, &parts);
}

static void take_out(screenbook_book *book, const ev_head *head, const screenbook_dropped *event, const screenbook_parts *parts) {
    screenbook_name name = {.name = parts->name, .whose = event->whose, .kind = event->kind};
    uint32_t place = screenbook_place_of(book, &name);
    if (place == SCREENBOOK_DOCUMENTS) return;
    screenbook_step step = {.when_us = time_of(head), .person = event->person, .doer = event->doer, .how = SCREENBOOK_TAKEN_OUT};
    put_step(&book->documents[place], &step, parts->reason);
    book->documents[place].changed_seq = head->seq;
    book->changes++;
}

void screenbook_book_on_dropped(screenbook_book *book, const ev_head *head, const screenbook_dropped *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, 0, event->kind};
    screenbook_parts parts;
    if (refused(book, screenbook_may_drop(book, event, tail)) || !screenbook_split(tail, &sizes, &parts)) return;
    if (event->what == SCREENBOOK_DROPPED_STORED) {
        take_out(book, head, event, &parts);
        return;
    }
    uint32_t place = screenbook_version_place(book, event->number);
    if (place != SCREENBOOK_VERSIONS) screenbook_clear(book, place);
}
