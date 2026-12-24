#include <string.h>

#include "lib/mod/switches/catalog/src/switches_inner.h"

static switches_row row_at(ev_bytes tail, uint32_t index) {
    switches_row row;
    memcpy(&row, tail.bytes + (size_t)index * sizeof row, sizeof row);
    return row;
}

static uint32_t rows_in(const switches_declared *event, ev_bytes tail) {
    uint32_t whole = tail.len / SWITCHES_ROW_BYTES;
    uint32_t count = event->count < whole ? event->count : whole;
    return count < SWITCHES_MOST ? count : SWITCHES_MOST;
}

static bool row_good(const switches_row *row) {
    if (row->name_bytes == 0 || row->name_bytes > SWITCHES_NAME_MOST) return false;
    if (row->about_bytes == 0 || row->about_bytes > SWITCHES_ABOUT_MOST) return false;
    return row->starts == SWITCHES_STARTS_OFF || row->starts == SWITCHES_STARTS_ON;
}

static void count_refused(switches_book *book) {
    if (book->refused < UINT32_MAX) book->refused++;
}

static bool is_declared(const switches_entry *entry, ev_bytes tail, uint32_t rows) {
    core_str_t name = switches_name_of(&entry->row);
    for (uint32_t index = 0; index < rows; index++) {
        switches_row row = row_at(tail, index);
        if (row_good(&row) && core_str_eq(switches_name_of(&row), name)) return true;
    }
    return false;
}

static void drop_others(switches_book *book, ev_bytes tail, uint32_t rows) {
    uint32_t held = switches_held(book);
    uint32_t kept = 0;
    for (uint32_t index = 0; index < held; index++) {
        if (!is_declared(&book->entries[index], tail, rows)) continue;
        if (kept != index) book->entries[kept] = book->entries[index];
        kept++;
    }
    memset(&book->entries[kept], 0, (SWITCHES_MOST - kept) * sizeof book->entries[0]);
    book->count = kept;
}

static void note_fully_on(switches_entry *entry, const ev_head *head) {
    if (!switches_fully_on(entry)) entry->fully_on_us = 0;
    else if (entry->fully_on_us == 0 && ev_time_known(head)) entry->fully_on_us = head->time_us;
}

static void declare(switches_book *book, const ev_head *head, const switches_row *row) {
    uint32_t place = switches_place(book, switches_name_of(row));
    switches_entry *entry;
    if (place == SWITCHES_MOST) {
        place = book->count;
        book->count++;
    }
    entry = &book->entries[place];
    entry->row = *row;
    note_fully_on(entry, head);
}

void switches_book_on_declared(switches_book *book, const ev_head *head, const switches_declared *event, ev_bytes tail) {
    uint32_t rows = rows_in(event, tail);
    drop_others(book, tail, rows);
    for (uint32_t index = 0; index < rows; index++) {
        switches_row row = row_at(tail, index);
        if (row_good(&row)) declare(book, head, &row);
        else count_refused(book);
    }
}

static void change_reach(switches_entry *entry, const switches_set *event) {
    if (event->state == SWITCHES_OFF || event->state == SWITCHES_ONE_PERSON) {
        entry->person = event->state == SWITCHES_ONE_PERSON ? event->customer : 0;
        entry->property = 0;
        entry->value = 0;
        entry->parts = 0;
    }
    if (event->state == SWITCHES_ONE_PROPERTY) {
        entry->property = event->property;
        entry->value = event->value;
        entry->parts = 0;
    }
    if (event->state == SWITCHES_SHARE) entry->parts = event->value;
    entry->state = event->state;
}

void switches_book_on_set(switches_book *book, const ev_head *head, const switches_set *event, ev_bytes tail) {
    core_str_t name = {(const char *)tail.bytes, event->name_bytes < tail.len ? event->name_bytes : tail.len};
    switches_entry *entry;
    if (switches_may_set(book, event, name) != SWITCHES_TAKEN) {
        count_refused(book);
        return;
    }
    entry = &book->entries[switches_place(book, name)];
    change_reach(entry, event);
    entry->question = event->question;
    entry->set_by = event->set_by;
    entry->set_us = ev_time_known(head) ? head->time_us : 0;
    note_fully_on(entry, head);
}
