#include <stdlib.h>
#include <string.h>

#include "lib/mod/switches/tests/switches_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NAMES = 6, OP_BYTES = 4, OPS_MOST = 48, ASKED = 24, PLACES = 2, GUARD = 0xA5 };

typedef struct model {
    bool known;
    bool starts_on;
    uint8_t state;
    uint64_t person;
    uint32_t country;
    uint32_t parts;
} model;

typedef struct guarded {
    unsigned char before[8];
    switches_book book;
    unsigned char after[8];
} guarded;

static const char *const names[NAMES] = {"a", "b", "ab", "cheaper_tea", "s", "sign"};
static const uint32_t values[] = {0, 1, 2, 9999, 10000, 10001, 500, UINT32_MAX};
static model models[NAMES];
static guarded box;
static _Alignas(8) unsigned char payload[sizeof(switches_declared) + SWITCHES_MOST * sizeof(switches_row)];

static void require(bool holds) {
    if (!holds) abort();
}

static void fold_declared(const uint8_t *code, const ev_head *head) {
    switches_declared event = {.count = (uint16_t)(code[3] == UINT8_MAX ? UINT16_MAX : 0)};
    uint32_t rows = 0;
    for (uint32_t index = 0; index < NAMES; index++) {
        switches_row row = {.name_bytes = (uint16_t)strlen(names[index]), .about_bytes = 1, .about = "x"};
        bool listed = (code[1] >> index & 1u) != 0;
        row.starts = (code[2] >> index & 1u) != 0 ? SWITCHES_STARTS_ON : SWITCHES_STARTS_OFF;
        memcpy(row.name, names[index], row.name_bytes);
        if (!listed) models[index] = (model){0};
        if (!listed) continue;
        models[index].known = true;
        models[index].starts_on = row.starts == SWITCHES_STARTS_ON;
        memcpy(payload + rows++ * sizeof row, &row, sizeof row);
    }
    if (event.count == 0) event.count = (uint16_t)rows;
    switches_book_on_declared(&box.book, head, &event, (ev_bytes){.bytes = payload, .len = rows * (uint32_t)sizeof(switches_row)});
}

static void set_model(model *entry, const switches_set *event) {
    if (event->state == SWITCHES_OFF || event->state == SWITCHES_ONE_PERSON) {
        *entry = (model){.known = true, .starts_on = entry->starts_on};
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
    bool taken = models[index].known && sensible(&event);
    event.name_bytes = (uint16_t)(code[3] >= 128 ? UINT16_MAX : length);
    switches_book_on_set(&box.book, head, &event, tail);
    require(box.book.refused == refused + (taken ? 0u : 1u));
    if (taken) set_model(&models[index], &event);
}

static bool in_country(const model *entry, const relroute_known *known) {
    return entry->country != 0 && known->properties[0] == entry->country;
}

static bool expected(const model *entry, const relroute_known *known, bool answer) {
    if (!entry->known || entry->state == SWITCHES_OFF) return false;
    if (entry->state == SWITCHES_ALL) return true;
    if (entry->state == SWITCHES_NEVER_SET || known->customer == 0) return entry->starts_on;
    if (known->customer == entry->person || in_country(entry, known)) return true;
    return entry->parts == 10000 || (entry->parts != 0 && answer);
}

static void check_answers(void) {
    for (uint32_t index = 0; index < NAMES; index++) {
        core_str_t name = core_str_from_cstr(names[index]);
        for (uint32_t asked = 0; asked < ASKED * PLACES; asked++) {
            relroute_known known = {.customer = asked % ASKED, .properties = {asked / ASKED}};
            bool answer = switches_on(&box.book, name, &known);
            require(answer == expected(&models[index], &known, answer));
        }
    }
}

static void check_lists(int64_t now_us) {
    switches_new list[NAMES];
    const switches_entry *old[NAMES];
    uint32_t count = switches_to_take_out(&box.book, now_us, old, NAMES);
    for (uint32_t index = 0; index < count; index++) require(old[index]->fully_on_us <= now_us);
    for (uint64_t customer = 0; customer < ASKED; customer++) {
        switches_asker asker = {.customer = customer};
        uint32_t found = switches_for(&box.book, &asker, list, NAMES);
        uint32_t wanted = 0;
        for (uint32_t index = 0; index < NAMES; index++) {
            wanted += models[index].state == SWITCHES_ONE_PERSON && models[index].person == customer ? 1u : 0u;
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
        if (data[place] % 4u == 0) fold_declared(data + place, &head);
        else fold_set(data + place, &head);
        check_answers();
        check_lists(INT64_MAX);
    }
    fold_wild(data, size, &head);
    for (size_t index = 0; index < sizeof box.before; index++) require(box.before[index] == GUARD && box.after[index] == GUARD);
    return 0;
}
