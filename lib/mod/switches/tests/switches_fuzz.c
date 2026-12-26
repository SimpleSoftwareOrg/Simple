#include <stdlib.h>
#include <string.h>

#include "lib/mod/switches/tests/switches_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NAMES = 6, OP_BYTES = 4, OPS_MOST = 48, ASKED = 24, PLACES = 2, GUARD = 0xA5, CROWDS = 240, STALE = 200 };

typedef struct model {
    bool known;
    bool absent;
    bool starts_on;
    uint8_t state;
    uint64_t person;
    uint32_t country;
    uint32_t parts;
    uint64_t order;
    int64_t left_us;
} model;

typedef struct guarded {
    unsigned char before[8];
    switches_book book;
    unsigned char after[8];
} guarded;

static const char *const names[NAMES] = {"a", "b", "ab", "cheaper_tea", "s", "sign"};
static const uint32_t values[] = {0, 1, 5000, 9999, 10000, 10001, 500, UINT32_MAX};
static model models[NAMES];
static guarded box;
static _Alignas(8) unsigned char payload[sizeof(switches_declared) + SWITCHES_MOST * sizeof(switches_row)];

static void require(bool holds) {
    if (!holds) abort();
}

static bool too_old(const model *entry, const ev_head *head) {
    const uint64_t days_400 = 34560000000000;
    bool may_go = entry->state == SWITCHES_NEVER_SET || entry->state == SWITCHES_ALL;
    if (!may_go || entry->left_us == 0 || !ev_time_known(head) || head->time_us < entry->left_us) return false;
    return (uint64_t)head->time_us - (uint64_t)entry->left_us >= days_400;
}

static void leave_model(model *entry, const ev_head *head) {
    entry->absent = entry->known;
    if (entry->absent && entry->left_us == 0 && ev_time_known(head)) entry->left_us = head->time_us;
}

static uint32_t put_row(uint32_t place, const char *name, uint8_t starts) {
    switches_row row = {.name_bytes = (uint16_t)strlen(name), .about_bytes = 1, .about = "x", .starts = starts};
    memcpy(row.name, name, row.name_bytes);
    memcpy(payload + place * sizeof row, &row, sizeof row);
    return place + 1;
}

static uint32_t put_crowd(uint32_t place, uint8_t which) {
    char name[] = "crowd_0_000";
    if (which < CROWDS) return place;
    name[6] = (char)('0' + which % 3u);
    for (uint32_t index = 0; place < SWITCHES_MOST; index++) {
        name[8] = (char)('0' + index / 100u % 10u);
        name[9] = (char)('0' + index / 10u % 10u);
        name[10] = (char)('0' + index % 10u);
        place = put_row(place, name, SWITCHES_STARTS_OFF);
    }
    return place;
}

static bool lighter_left(uint8_t state) {
    static const uint8_t weights[] = {0, 5, 4, 3, 2, 1};
    for (uint32_t index = 0; index < box.book.count; index++) {
        const switches_entry *entry = &box.book.entries[index];
        if (entry->absent && weights[entry->state] < weights[state]) return true;
    }
    return false;
}

static void check_gone(const model *entry, bool old) {
    require(entry->absent);
    if (old) return;
    require(box.book.count == SWITCHES_MOST);
    require(!lighter_left(entry->state));
}

static bool is_named(const char *name) {
    static core_str_t list[SWITCHES_DROPPED_NAMES];
    uint32_t count = switches_last_dropped(&box.book, list, SWITCHES_DROPPED_NAMES);
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(list[index], core_str_from_cstr(name))) return true;
    }
    return false;
}

static uint32_t count_lost(const model *entry, const char *name) {
    if (entry->state == SWITCHES_NEVER_SET || entry->state == SWITCHES_ALL) return 0;
    require(is_named(name));
    return 1;
}

static void check_dropped(const ev_head *head, uint32_t dropped) {
    for (uint32_t index = 0; index < NAMES; index++) {
        model *entry = &models[index];
        const switches_entry *held = switches_find(&box.book, core_str_from_cstr(names[index]));
        bool old = entry->absent && too_old(entry, head);
        require(held == NULL || (held->order == entry->order && !old));
        if (held != NULL || !entry->known) continue;
        check_gone(entry, old);
        dropped += count_lost(entry, names[index]);
        *entry = (model){0};
    }
    require(box.book.dropped == dropped);
}

static void fold_declared(const uint8_t *code, const ev_head *head) {
    switches_declared event = {.count = (uint16_t)(code[3] == UINT8_MAX ? UINT16_MAX : 0)};
    uint32_t rows = 0;
    uint32_t dropped = box.book.dropped;
    for (uint32_t index = 0; index < NAMES; index++) {
        uint8_t starts = (code[2] >> index & 1u) != 0 ? SWITCHES_STARTS_ON : SWITCHES_STARTS_OFF;
        if ((code[1] >> index & 1u) == 0) {
            leave_model(&models[index], head);
            continue;
        }
        if (!models[index].known) models[index].order = head->seq;
        models[index].known = true;
        models[index].absent = false;
        models[index].left_us = 0;
        models[index].starts_on = starts == SWITCHES_STARTS_ON;
        rows = put_row(rows, names[index], starts);
    }
    rows = put_crowd(rows, code[3]);
    if (event.count == 0) event.count = (uint16_t)rows;
    switches_book_on_declared(&box.book, head, &event, (ev_bytes){.bytes = payload, .len = rows * (uint32_t)sizeof(switches_row)});
    check_dropped(head, dropped);
}

static void set_model(model *entry, const switches_set *event) {
    if (event->state == SWITCHES_OFF || event->state == SWITCHES_ONE_PERSON) {
        *entry = (model){.known = true, .absent = entry->absent, .starts_on = entry->starts_on, .left_us = entry->left_us};
    }
    if (event->state == SWITCHES_ONE_PERSON) entry->person = event->customer;
    if (event->state == SWITCHES_ONE_PROPERTY) entry->country = event->value;
    if (event->state == SWITCHES_ONE_PROPERTY) entry->parts = 0;
    if (event->state == SWITCHES_SHARE) entry->parts = event->value;
    entry->state = event->state;
}

static bool sensible(const switches_set *event) {
    if (event->state == SWITCHES_ONE_PERSON) return event->customer != 0;
    if (event->state == SWITCHES_ONE_PROPERTY) return event->value != 0;
    if (event->state == SWITCHES_SHARE) return event->value != 0 && event->value <= 10000;
    return event->state == SWITCHES_OFF || event->state == SWITCHES_ALL;
}

static void fold_set(const uint8_t *code, const ev_head *head) {
    uint32_t index = code[1] % NAMES;
    uint32_t length = (uint32_t)strlen(names[index]);
    switches_set event = {.customer = code[2] % ASKED, .value = values[code[3] % 8u], .state = code[2] % 7u};
    ev_bytes tail = {.bytes = (const unsigned char *)names[index], .len = length};
    uint32_t refused = box.book.refused;
    bool saw_the_last = code[1] < STALE || code[1] == 220;
    bool may_be = event.state == SWITCHES_OFF || (saw_the_last && !models[index].absent);
    bool taken = models[index].known && sensible(&event) && may_be;
    event.after_order = saw_the_last ? models[index].order : models[index].order + code[1] - 220u;
    event.name_bytes = (uint16_t)(code[3] >= 128 ? UINT16_MAX : length);
    switches_book_on_set(&box.book, head, &event, tail);
    require(box.book.refused == refused + (taken ? 0u : 1u));
    if (!taken) return;
    set_model(&models[index], &event);
    models[index].order = head->seq;
}

static bool in_country(const model *entry, const relroute_known *known) {
    return entry->country != 0 && known->properties[0] == entry->country;
}

static uint64_t shift_and_times(uint64_t number, uint32_t shift, uint64_t factor) {
    return (number ^ number >> shift) * factor;
}

static uint64_t scattered(uint64_t number) {
    number = shift_and_times(number, 30, UINT64_C(13787848793156543929));
    number = shift_and_times(number, 27, UINT64_C(10723151780598845931));
    return shift_and_times(number, 31, 1);
}

static bool in_share(const char *name, uint64_t customer, uint32_t parts) {
    uint64_t number = UINT64_C(14695981039346656037);
    for (const char *letter = name; *letter != '\0'; letter++) number = (number ^ (uint64_t)*letter) * UINT64_C(1099511628211);
    return scattered(scattered(number) ^ customer) % 10000 < parts;
}

static bool expected(const model *entry, const char *name, const relroute_known *known) {
    if (!entry->known || entry->absent || entry->state == SWITCHES_OFF) return false;
    if (entry->state == SWITCHES_ALL) return true;
    if (entry->state == SWITCHES_NEVER_SET || known->customer == 0) return entry->starts_on;
    if (known->customer == entry->person || in_country(entry, known)) return true;
    return in_share(name, known->customer, entry->parts);
}

static void check_answers(void) {
    for (uint32_t index = 0; index < NAMES; index++) {
        core_str_t name = core_str_from_cstr(names[index]);
        for (uint32_t asked = 0; asked < ASKED * PLACES; asked++) {
            relroute_known known = {.customer = asked % ASKED, .properties = {asked / ASKED}};
            require(switches_on(&box.book, name, &known) == expected(&models[index], names[index], &known));
        }
    }
}

static void check_lists(int64_t now_us) {
    static switches_new list[NAMES];
    static const switches_entry *old[NAMES];
    uint32_t count = switches_to_take_out(&box.book, now_us, old, NAMES);
    for (uint32_t index = 0; index < count; index++) require(!old[index]->absent && old[index]->fully_on_us <= now_us);
    for (uint64_t customer = 0; customer < ASKED; customer++) {
        switches_asker asker = {.customer = customer};
        uint32_t found = switches_for(&box.book, &asker, list, NAMES);
        uint32_t wanted = 0;
        for (uint32_t index = 0; index < NAMES; index++) {
            const model *entry = &models[index];
            wanted += !entry->absent && entry->state == SWITCHES_ONE_PERSON && entry->person == customer ? 1u : 0u;
        }
        require(found == wanted);
    }
}

static void fold_wild(const uint8_t *data, size_t size, const ev_head *head) {
    switches_declared declared = {.count = UINT16_MAX};
    switches_set set;
    size_t bytes = size < sizeof payload ? size : sizeof payload;
    relroute_known known = {.customer = 1};
    memcpy(payload, data, bytes);
    switches_book_on_declared(&box.book, head, &declared, (ev_bytes){.bytes = payload, .len = (uint32_t)bytes});
    require(box.book.count <= SWITCHES_MOST);
    if (bytes < sizeof set) return;
    memcpy(&set, payload, sizeof set);
    switches_book_on_set(&box.book, head, &set, (ev_bytes){.bytes = payload, .len = (uint32_t)bytes});
    (void)switches_on(&box.book, (core_str_t){(const char *)payload, bytes % SWITCHES_NAME_MOST}, &known);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ev_head head = {.time_us = 1};
    memset(&box, 0, sizeof box);
    memset(box.before, GUARD, sizeof box.before);
    memset(box.after, GUARD, sizeof box.after);
    memset(models, 0, sizeof models);
    for (size_t place = 0; place + OP_BYTES <= size && place < (size_t)OPS_MOST * OP_BYTES; place += OP_BYTES) {
        head.time_us = data[place] == UINT8_MAX ? INT64_MIN : head.time_us + (int64_t)data[place] * 1000000000000;
        head.seq += 1 + data[place] % 3u;
        if (data[place] % 4u == 0) fold_declared(data + place, &head);
        else fold_set(data + place, &head);
        check_answers();
        check_lists(INT64_MAX);
    }
    fold_wild(data, size, &head);
    for (size_t index = 0; index < sizeof box.before; index++) require(box.before[index] == GUARD && box.after[index] == GUARD);
    return 0;
}
