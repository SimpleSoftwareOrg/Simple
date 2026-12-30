#include <stddef.h>

#include "lib/base/core/units.h"
#include "lib/mod/switches/catalog/src/switches_inner.h"

static const uint64_t name_start = 0xCBF29CE484222325u;
static const uint64_t name_factor = 0x100000001B3u;
static const uint64_t day_us = (uint64_t)CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

uint32_t switches_held(const switches_book *book) {
    return book->count < SWITCHES_MOST ? book->count : SWITCHES_MOST;
}

core_str_t switches_name_of(const switches_row *row) {
    return (core_str_t){row->name, row->name_bytes < SWITCHES_NAME_MOST ? row->name_bytes : SWITCHES_NAME_MOST};
}

core_str_t switches_about_of(const switches_row *row) {
    return (core_str_t){row->about, row->about_bytes < SWITCHES_ABOUT_MOST ? row->about_bytes : SWITCHES_ABOUT_MOST};
}

bool switches_fully_on(const switches_entry *entry) {
    if (entry->state == SWITCHES_NEVER_SET) return entry->row.starts == SWITCHES_STARTS_ON;
    return entry->state == SWITCHES_ALL;
}

bool switches_days_passed(int64_t since_us, int64_t now_us, uint32_t days) {
    if (since_us == 0 || now_us < since_us) return false;
    return (uint64_t)now_us - (uint64_t)since_us >= days * day_us;
}

uint32_t switches_place(const switches_book *book, core_str_t name) {
    uint32_t held = switches_held(book);
    uint32_t index = 0;
    while (index < held && !core_str_eq(switches_name_of(&book->entries[index].row), name)) index++;
    return index < held ? index : SWITCHES_MOST;
}

const switches_entry *switches_find(const switches_book *book, core_str_t name) {
    uint32_t place = switches_place(book, name);
    return place < SWITCHES_MOST ? &book->entries[place] : NULL;
}

uint32_t switches_last_dropped(const switches_book *book, core_str_t *list, uint32_t room) {
    uint32_t found = 0;
    for (; found < room && found < SWITCHES_DROPPED_NAMES && book->last_dropped[found].name_bytes != 0; found++) {
        const switches_dropped *dropped = &book->last_dropped[found];
        list[found] = (core_str_t){dropped->name, dropped->name_bytes};
    }
    return found;
}

static bool value_good(const switches_set *event) {
    return event->value != 0 && event->property <= SWITCHES_PROPERTY_LAST;
}

static bool share_good(const switches_set *event) {
    return event->value >= 1 && event->value <= RELROUTE_WHOLE;
}

static switches_answer order_good(const switches_set *event) {
    if (event->state < SWITCHES_OFF || event->state > SWITCHES_ALL) return SWITCHES_UNKNOWN_STATE;
    if (event->state == SWITCHES_ONE_PERSON && event->customer == 0) return SWITCHES_WITHOUT_PERSON;
    if (event->state == SWITCHES_ONE_PROPERTY && !value_good(event)) return SWITCHES_WITHOUT_VALUE;
    if (event->state == SWITCHES_SHARE && !share_good(event)) return SWITCHES_BAD_SHARE;
    return SWITCHES_TAKEN;
}

static bool saw_the_last(const switches_entry *entry, const switches_set *event) {
    return event->after_order != 0 && event->after_order == entry->order;
}

switches_answer switches_may_set(const switches_book *book, const switches_set *event, core_str_t name) {
    const switches_entry *entry = switches_find(book, name);
    switches_answer answer;
    if (entry == NULL) return SWITCHES_UNKNOWN_NAME;
    if (entry->absent && event->state != SWITCHES_OFF) return SWITCHES_IS_ABSENT;
    answer = order_good(event);
    if (answer != SWITCHES_TAKEN || event->state == SWITCHES_OFF) return answer;
    return saw_the_last(entry, event) ? SWITCHES_TAKEN : SWITCHES_OUT_OF_DATE;
}

static uint64_t number_of(core_str_t name) {
    uint64_t number = name_start;
    for (size_t index = 0; index < name.len; index++) number = (number ^ (unsigned char)name.ptr[index]) * name_factor;
    return number;
}

static relroute_share share_of(const switches_entry *entry) {
    relroute_share share = {.release = number_of(switches_name_of(&entry->row)), .always = entry->person};
    share.property = entry->property;
    share.value = entry->value;
    share.parts = entry->parts;
    return share;
}

bool switches_on(const switches_book *book, core_str_t name, const relroute_known *known) {
    const switches_entry *entry = switches_find(book, name);
    relroute_share share;
    if (entry == NULL || entry->absent || entry->state == SWITCHES_OFF) return false;
    if (entry->state == SWITCHES_ALL) return true;
    if (entry->state == SWITCHES_NEVER_SET || known->customer == 0) return entry->row.starts == SWITCHES_STARTS_ON;
    share = share_of(entry);
    return relroute_version_of(&share, known) == RELROUTE_NEW;
}

uint32_t switches_list(const switches_book *book, const switches_entry **list, uint32_t room) {
    uint32_t held = switches_held(book);
    uint32_t found = 0;
    for (; found < held && found < room; found++) list[found] = &book->entries[found];
    return found;
}

static uint8_t reach_of(const switches_asker *asker, core_str_t name) {
    for (uint32_t index = 0; index < asker->next_count; index++) {
        if (core_str_eq(asker->next[index].name, name)) return asker->next[index].reach;
    }
    return SWITCHES_REACH_UNKNOWN;
}

uint32_t switches_for(const switches_book *book, const switches_asker *asker, switches_new *list, uint32_t room) {
    uint32_t held = switches_held(book);
    uint32_t found = 0;
    for (uint32_t index = 0; index < held && found < room; index++) {
        const switches_entry *entry = &book->entries[index];
        core_str_t name = switches_name_of(&entry->row);
        if (entry->absent || entry->state != SWITCHES_ONE_PERSON || entry->person != asker->customer) continue;
        list[found] = (switches_new){.name = name, .about = switches_about_of(&entry->row), .order = entry->order,
                                     .reach = reach_of(asker, name)};
        found++;
    }
    return found;
}

uint32_t switches_to_take_out(const switches_book *book, int64_t now_us, const switches_entry **list, uint32_t room) {
    uint32_t held = switches_held(book);
    uint32_t found = 0;
    for (uint32_t index = 0; index < held && found < room; index++) {
        const switches_entry *entry = &book->entries[index];
        if (entry->absent || !switches_days_passed(entry->fully_on_us, now_us, SWITCHES_TAKE_OUT_DAYS)) continue;
        list[found] = entry;
        found++;
    }
    return found;
}
