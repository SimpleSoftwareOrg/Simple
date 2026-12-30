#include <string.h>

#include "lib/mod/switches/catalog/src/switches_inner.h"
#include "lib/rt/evcontract/evsource.h"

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

static void count_one(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static bool is_declared(const switches_entry *entry, ev_bytes tail, uint32_t rows) {
    core_str_t name = switches_name_of(&entry->row);
    for (uint32_t index = 0; index < rows; index++) {
        switches_row row = row_at(tail, index);
        if (row_good(&row) && core_str_eq(switches_name_of(&row), name)) return true;
    }
    return false;
}

static void leave(switches_entry *entry, const ev_head *head) {
    if (!entry->absent) {
        entry->absent = true;
        entry->absent_seq = head->seq;
        if (!ev_time_known(head)) entry->fully_on_us = 0;
    }
    if (entry->absent_us == 0 && ev_time_known(head)) entry->absent_us = head->time_us;
}

static int64_t without_absence(const switches_entry *entry, const ev_head *head) {
    if (entry->fully_on_us == 0 || !ev_time_known(head) || entry->absent_us < entry->fully_on_us) return 0;
    if (head->time_us <= entry->absent_us) return entry->fully_on_us;
    return (int64_t)((uint64_t)entry->fully_on_us + ((uint64_t)head->time_us - (uint64_t)entry->absent_us));
}

static void come_back(switches_entry *entry, const ev_head *head) {
    if (!entry->absent) return;
    entry->fully_on_us = without_absence(entry, head);
    entry->absent = false;
    entry->absent_us = 0;
    entry->absent_seq = 0;
}

static void compare_with_table(switches_book *book, const ev_head *head, ev_bytes tail, uint32_t rows) {
    uint32_t held = switches_held(book);
    for (uint32_t index = 0; index < held; index++) {
        switches_entry *entry = &book->entries[index];
        if (is_declared(entry, tail, rows)) come_back(entry, head);
        else leave(entry, head);
    }
}

static void note_dropped(switches_book *book, const switches_entry *entry) {
    switches_dropped *names = book->last_dropped;
    if (entry->state == SWITCHES_NEVER_SET) return;
    count_one(entry->state == SWITCHES_ALL ? &book->finished : &book->dropped);
    if (entry->state == SWITCHES_ALL) return;
    memmove(&names[1], &names[0], (SWITCHES_DROPPED_NAMES - 1) * sizeof names[0]);
    memcpy(names[0].name, entry->row.name, sizeof names[0].name);
    names[0].name_bytes = entry->row.name_bytes;
}

static bool too_old(const switches_entry *entry, const ev_head *head) {
    if (!entry->absent || (entry->state != SWITCHES_NEVER_SET && entry->state != SWITCHES_ALL)) return false;
    return switches_days_passed(entry->absent_us, head->time_us, SWITCHES_ABSENT_DAYS);
}

static void drop_old(switches_book *book, const ev_head *head) {
    uint32_t held = switches_held(book);
    uint32_t kept = 0;
    for (uint32_t index = 0; index < held; index++) {
        if (too_old(&book->entries[index], head)) {
            note_dropped(book, &book->entries[index]);
            continue;
        }
        if (kept != index) book->entries[kept] = book->entries[index];
        kept++;
    }
    memset(&book->entries[kept], 0, (SWITCHES_MOST - kept) * sizeof book->entries[0]);
    book->count = kept;
}

static uint8_t weight_of(const switches_entry *entry) {
    static const uint8_t weights[] = {[SWITCHES_NEVER_SET] = 0, [SWITCHES_ALL] = 1, [SWITCHES_SHARE] = 2,
                                      [SWITCHES_ONE_PROPERTY] = 3, [SWITCHES_ONE_PERSON] = 4, [SWITCHES_OFF] = 5};
    return weights[entry->state];
}

static bool goes_before(const switches_entry *entry, const switches_entry *other) {
    uint8_t weight = weight_of(entry);
    uint8_t other_weight = weight_of(other);
    return weight == other_weight ? entry->absent_seq < other->absent_seq : weight < other_weight;
}

static uint32_t first_to_go(const switches_book *book) {
    uint32_t first = SWITCHES_MOST;
    for (uint32_t index = 0; index < SWITCHES_MOST; index++) {
        if (!book->entries[index].absent) continue;
        if (first == SWITCHES_MOST || goes_before(&book->entries[index], &book->entries[first])) first = index;
    }
    return first;
}

static uint32_t make_room(switches_book *book) {
    uint32_t place = switches_held(book);
    if (place < SWITCHES_MOST) {
        book->count++;
        return place;
    }
    place = first_to_go(book);
    if (place == SWITCHES_MOST) return place;
    note_dropped(book, &book->entries[place]);
    memset(&book->entries[place], 0, sizeof book->entries[0]);
    return place;
}

static void note_fully_on(switches_entry *entry, const ev_head *head) {
    if (!switches_fully_on(entry)) entry->fully_on_us = 0;
    else if (entry->fully_on_us == 0 && ev_time_known(head)) entry->fully_on_us = head->time_us;
}

static bool declare(switches_book *book, const ev_head *head, const switches_row *row) {
    uint32_t place = switches_place(book, switches_name_of(row));
    if (place == SWITCHES_MOST) {
        place = make_room(book);
        if (place == SWITCHES_MOST) return false;
        book->entries[place].order = head->seq;
    }
    book->entries[place].row = *row;
    note_fully_on(&book->entries[place], head);
    return true;
}

ev_head switches_routed_head(const ev_head *head) {
    ev_head source = *head;
    source.seq = ev_source_seq(head);
    return source;
}

void switches_book_on_declared(switches_book *book, const ev_head *head, const switches_declared *event, ev_bytes tail) {
    uint32_t rows = rows_in(event, tail);
    compare_with_table(book, head, tail, rows);
    drop_old(book, head);
    for (uint32_t index = 0; index < rows; index++) {
        switches_row row = row_at(tail, index);
        if (!row_good(&row) || !declare(book, head, &row)) count_one(&book->refused);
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
        count_one(&book->refused);
        return;
    }
    entry = &book->entries[switches_place(book, name)];
    change_reach(entry, event);
    entry->question = event->question;
    entry->set_by = event->set_by;
    entry->set_us = ev_time_known(head) ? head->time_us : 0;
    if (entry->absent) entry->absent_seq = head->seq;
    entry->order = head->seq;
    note_fully_on(entry, head);
}
