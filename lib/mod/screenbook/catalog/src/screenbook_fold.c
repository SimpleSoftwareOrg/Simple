#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

typedef struct screenbook_maker {
    int64_t when_us;
    uint32_t person;
    uint8_t doer;
    uint8_t reserved[3];
} screenbook_maker;

typedef struct screenbook_move {
    screenbook_maker maker;
    uint32_t number;
    uint8_t how;
    uint8_t reserved[3];
} screenbook_move;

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

static screenbook_version *put_parts(screenbook_book *book, uint32_t place, const screenbook_parts *parts) {
    screenbook_version *held = &book->versions[place];
    held->name_bytes = core_at_most_u8(parts->name.len, SCREENBOOK_NAME_BYTES);
    held->reason_bytes = core_at_most_u8(parts->reason.len, SCREENBOOK_REASON_BYTES);
    held->text_bytes = core_at_most_u16(parts->text.len, SCREENBOOK_TEXT_BYTES);
    memcpy(held->name, parts->name.ptr, held->name_bytes);
    if (held->reason_bytes != 0) memcpy(held->reason, parts->reason.ptr, held->reason_bytes);
    held->text_at = book->store_used;
    memcpy(book->store + held->text_at, parts->text.ptr, held->text_bytes);
    book->store_used += held->text_bytes;
    return held;
}

static void put_tried(screenbook_version *held, const ev_head *head, const screenbook_tried *event) {
    held->standard = event->standard;
    held->when_us = time_of(head);
    held->number = event->number;
    held->made_from = event->made_from;
    held->whose = event->whose;
    held->person = event->person;
    held->kind = event->kind;
    held->doer = event->doer;
}

void screenbook_book_on_tried(screenbook_book *book, const ev_head *head, const screenbook_tried *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, event->text_bytes, event->kind};
    screenbook_parts parts;
    if (event->kind > SCREENBOOK_KIND_LAST) note_number(book, event->number);
    if (refused(book, screenbook_may_try(book, event, tail)) || !screenbook_split(tail, &sizes, &parts)) return;
    note_number(book, event->number);
    uint32_t leaving = screenbook_version_place(book, screenbook_try_that_leaves(book));
    if (leaving != SCREENBOOK_VERSIONS) screenbook_clear(book, leaving);
    put_tried(put_parts(book, screenbook_free_place(book), &parts), head, event);
}

static void put_step(screenbook_document *document, const screenbook_move *move, core_str_t reason) {
    memmove(&document->steps[1], &document->steps[0], (SCREENBOOK_STEPS - 1) * sizeof document->steps[0]);
    screenbook_step *step = &document->steps[0];
    memset(step, 0, sizeof *step);
    step->when_us = move->maker.when_us;
    step->number = move->number;
    step->before = document->current;
    step->person = move->maker.person;
    step->doer = move->maker.doer;
    step->how = move->how;
    step->reason_bytes = core_at_most_u8(reason.len, SCREENBOOK_REASON_BYTES);
    if (reason.len != 0) memcpy(step->reason, reason.ptr, step->reason_bytes);
    if (document->step_count < UINT32_MAX) document->step_count++;
    document->current = move->number;
}

static screenbook_maker maker_of(const screenbook_version *held, const ev_head *head, const screenbook_kept *event) {
    if (held->number == event->number) return (screenbook_maker){held->when_us, held->person, held->doer, {0}};
    return (screenbook_maker){time_of(head), event->person, event->doer, {0}};
}

static void put_kept(screenbook_version *held, const screenbook_maker *maker, const screenbook_kept *event) {
    held->standard = event->standard;
    held->when_us = maker->when_us;
    held->number = event->number;
    held->made_from = event->made_from;
    held->whose = event->whose;
    held->person = maker->person;
    held->kind = event->kind;
    held->doer = maker->doer;
    held->kept = true;
}

static void keep(screenbook_book *book, const ev_head *head, const screenbook_kept *event, const screenbook_parts *parts) {
    screenbook_name name = {.name = parts->name, .whose = event->whose, .kind = event->kind};
    screenbook_document *document = screenbook_open_document(book, &name);
    uint32_t place = screenbook_version_place(book, event->number);
    if (place == SCREENBOOK_VERSIONS) place = screenbook_free_place(book);
    if (document == NULL || place == SCREENBOOK_VERSIONS) return;
    screenbook_maker maker = maker_of(&book->versions[place], head, event);
    note_number(book, event->number);
    if (book->versions[place].number != 0) screenbook_clear(book, place);
    put_kept(put_parts(book, place, parts), &maker, event);
    const screenbook_move move = {{time_of(head), event->person, event->doer, {0}}, event->number, event->how, {0}};
    put_step(document, &move, parts->reason);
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
    const screenbook_move move = {{time_of(head), event->person, event->doer, {0}}, 0, SCREENBOOK_TAKEN_OUT, {0}};
    put_step(&book->documents[place], &move, parts->reason);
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
