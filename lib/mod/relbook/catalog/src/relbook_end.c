#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static bool is_way_back(uint8_t result) {
    return result == RELEASE_TAKEN_BACK || result == RELEASE_SENT_BACK;
}

static void add_entry(relbook_book *book, const ev_head *head, const release_ended *event) {
    memmove(&book->ended[1], &book->ended[0], (RELBOOK_ENDED - 1) * sizeof book->ended[0]);
    memset(&book->ended[0], 0, sizeof book->ended[0]);
    if (book->ended_count < RELBOOK_ENDED) book->ended_count++;
    book->ended[0].end = *event;
    book->ended[0].time_us = head->time_us;
}

static void keep_facts(relbook_ended *entry, const relbook_row *row) {
    core_str_t name = relbook_name(row);
    entry->stopped = row->stopped;
    entry->stop = row->stop;
    entry->due = row->due;
    entry->shown = row->shown;
    memcpy(entry->piece, row->piece, sizeof entry->piece);
    memcpy(entry->old_digest, row->old_digest, sizeof entry->old_digest);
    memcpy(entry->new_digest, row->new_digest, sizeof entry->new_digest);
    memcpy(entry->commit, row->commit, sizeof entry->commit);
    memcpy(entry->name, name.ptr, name.len);
    entry->name_bytes = row->name_bytes;
    entry->step = row->step;
    entry->stage = row->stage;
}

static bool system_is_used(const relbook_book *book, uint32_t system) {
    if (book->systems[system].now.live != 0u) return true;
    for (uint32_t place = 0; place < book->count; place++) {
        if (book->rows[place].system == system) return true;
    }
    return false;
}

static void free_system(relbook_book *book, uint32_t system) {
    if (!system_is_used(book, system)) memset(&book->systems[system], 0, sizeof book->systems[system]);
}

static void drop_row(relbook_book *book, uint32_t place) {
    uint32_t last = book->count - 1u;
    memmove(&book->rows[place], &book->rows[place + 1u], (size_t)(last - place) * sizeof book->rows[0]);
    memset(&book->rows[last], 0, sizeof book->rows[0]);
    book->count = last;
}

static void take_back(relbook_system *system) {
    relbook_pair gone = system->now;
    system->now = system->before;
    memset(&system->before, 0, sizeof system->before);
    if (system->now.release != 0u) return;
    memcpy(system->now.new_digest, gone.old_digest, sizeof gone.old_digest);
    system->now.live = !relbook_no_digest(gone.old_digest);
}

static bool bars(const release_ended *event) {
    return is_way_back(event->result) && event->reason != RELEASE_PLAN_IS_OVER && event->reason != RELEASE_BELOW_WAS_STOPPED;
}

static bool may_end(const relbook_row *row, uint8_t result) {
    if (result == RELEASE_LIVE) return row->stage == RELEASE_TO_ALL || row->stage == RELEASE_ATTACHED;
    if (result == RELEASE_REFUSED || result == RELEASE_NOTHING) return row->step == 0u;
    return is_way_back(result);
}

static void end_row(relbook_book *book, uint32_t place, const ev_head *head, const release_ended *event) {
    const relbook_row *row = &book->rows[place];
    uint32_t system = row->system;
    if (!may_end(row, event->result)) return;
    add_entry(book, head, event);
    keep_facts(&book->ended[0], row);
    if (event->result == RELEASE_LIVE) book->systems[system].now.live = 1;
    if (is_way_back(event->result) && row->step > 0u) take_back(&book->systems[system]);
    if (bars(event)) relbook_add_bar(book, row->new_digest);
    drop_row(book, place);
    free_system(book, system);
}

static relbook_ended *entry_of_live(relbook_book *book, const relbook_system *system, const ev_head *head, const release_ended *event) {
    relbook_ended *entry = relbook_ended_at(book, event->project, event->release);
    if (entry != NULL) return entry;
    add_entry(book, head, event);
    entry = &book->ended[0];
    memcpy(entry->old_digest, system->now.old_digest, sizeof entry->old_digest);
    memcpy(entry->new_digest, system->now.new_digest, sizeof entry->new_digest);
    memcpy(entry->name, system->name, sizeof entry->name);
    entry->name_bytes = core_at_most_u16(system->name_bytes, RELEASE_NAME_MOST);
    return entry;
}

static void take_back_live(relbook_book *book, uint32_t place, const ev_head *head, const release_ended *event) {
    relbook_system *system = &book->systems[place];
    relbook_ended *entry = entry_of_live(book, system, head, event);
    entry->end = *event;
    entry->time_us = head->time_us;
    relbook_add_bar(book, system->now.new_digest);
    take_back(system);
    free_system(book, place);
}

static bool is_an_answer(const relbook_book *book, const release_ended *event) {
    if (event->result != RELEASE_REFUSED && event->result != RELEASE_NOTHING) return false;
    return event->release - 1u < relbook_last(book, event->project);
}

static void end_later(relbook_book *book, const ev_head *head, const release_ended *event) {
    relbook_ended *entry = relbook_ended_at(book, event->project, event->release);
    uint32_t live = relbook_live_place(book, event->project, event->release);
    if (live < RELBOOK_SYSTEMS) {
        if (is_way_back(event->result)) take_back_live(book, live, head, event);
        return;
    }
    if (entry == NULL && is_an_answer(book, event)) {
        add_entry(book, head, event);
        return;
    }
    if (entry != NULL && is_way_back(entry->end.result) && event->result == RELEASE_WAY_BACK_FAILED) entry->end.result = event->result;
}

void relbook_book_on_ended(relbook_book *book, const ev_head *head, const release_ended *event) {
    uint32_t place = relbook_place(book, event->project, event->release);
    if (place < book->count) end_row(book, place, head, event);
    else end_later(book, head, event);
}
