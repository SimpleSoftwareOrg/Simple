#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { RUN_BYTES = 8 };

static char said[KEYSERVE_KIT_LINES];
static core_buf_t lines;

void keyserve_kit_lines_reset(void) {
    memset(said, 0, sizeof said);
    CORE_BUF_START(&lines, said);
}

bool keyserve_kit_host_stops;

void keyserve_kit_say(void *context, bool error, core_str_t line) {
    (void)context;
    if (keyserve_kit_host_stops && !error) evhost_close(&keyserve_kit_host);
    core_buf_put_str(&lines, core_str_from_cstr(error ? "E " : "I "));
    core_buf_put_str(&lines, line);
    core_buf_put_char(&lines, '\n');
}

const char *keyserve_kit_lines(void) {
    return core_buf_cstr(&lines);
}

static const keybook_row *keyserve_kit_row(uint32_t number) {
    const keybook *book = &keyserve_kit_store.keys.book;
    const keybook_rule *rules = keyserve_kit_store.keys.config.rules;
    for (size_t rule = 0; rule < KEYSERVE_KIT_RULES; rule++) {
        for (size_t index = 0; rules[rule].number == number && index < book->count; index++) {
            core_str_t name = {.ptr = book->rows[index].name, .len = book->rows[index].name_len};
            if (core_str_eq(name, core_str_from_cstr(rules[rule].name))) return &book->rows[index];
        }
    }
    return NULL;
}

core_str_t keyserve_kit_value(uint32_t number) {
    const keybook_row *row = keyserve_kit_row(number);
    if (row == NULL || row->current.stamp.len > KEYBOOK_VALUE_MAX) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = row->current.bytes, .len = row->current.stamp.len};
}

bool keyserve_kit_holds(uint32_t number, const char *value) {
    return core_str_eq(keyserve_kit_value(number), core_str_from_cstr(value));
}

uint64_t keyserve_kit_change(uint32_t number) {
    const keybook_row *row = keyserve_kit_row(number);
    return row == NULL ? 0 : row->current.stamp.change;
}

static size_t keyserve_kit_runs_at(const unsigned char *place, core_str_t value) {
    size_t found = 0;
    for (size_t start = 0; start + RUN_BYTES <= value.len; start++) {
        found += memcmp(place, value.ptr + start, RUN_BYTES) == 0 ? 1u : 0u;
    }
    return found;
}

size_t keyserve_kit_runs(const void *bytes, size_t len, core_str_t value) {
    const unsigned char *place = bytes;
    bool starts[UINT8_MAX + 1] = {false};
    size_t found = 0;
    ctest_raw(bytes, len);
    for (size_t index = 0; index < value.len; index++) starts[(unsigned char)value.ptr[index]] = true;
    for (size_t index = 0; index + RUN_BYTES <= len; index++) {
        if (starts[place[index]]) found += keyserve_kit_runs_at(place + index, value);
    }
    return found;
}

static size_t keyserve_kit_answer_runs(core_str_t value) {
    size_t found = 0;
    for (size_t index = 0; index < KEYSERVE_KIT_CLIENTS; index++) {
        found += keyserve_kit_runs(keyserve_kit_clients[index].output, keyserve_kit_clients[index].out_len, value);
    }
    return found;
}

size_t keyserve_kit_leaks(const char *value) {
    const secrets_keys *keys = &keyserve_kit_store.keys;
    core_str_t whole = core_str_from_cstr(value);
    size_t found = keyserve_kit_answer_runs(whole) + keyserve_kit_disk_runs(whole);
    found += keyserve_kit_runs(&keyserve_kit_driver, sizeof keyserve_kit_driver, whole);
    found += keyserve_kit_runs(&keyserve_kit_book, sizeof keyserve_kit_book, whole);
    found += keyserve_kit_runs(&keyserve_kit_host, sizeof keyserve_kit_host, whole);
    found += keyserve_kit_runs(said, sizeof said, whole);
    found += keyserve_kit_runs(&keys->draft, sizeof keys->draft, whole);
    found += keyserve_kit_runs(keys->file, sizeof keys->file, whole);
    return found;
}

size_t keyserve_kit_stored(const char *value) {
    const keybook *book = &keyserve_kit_store.keys.book;
    core_str_t left = {.ptr = NULL, .len = sizeof *book};
    core_str_t needle = core_str_from_cstr(value);
    const void *start = book;
    size_t count = 0;
    size_t place;
    left.ptr = start;
    place = core_str_find(left, needle);
    while (place != CORE_NPOS) {
        count++;
        left = (core_str_t){.ptr = left.ptr + place + 1u, .len = left.len - place - 1u};
        place = core_str_find(left, needle);
    }
    return count;
}

static bool keyserve_kit_zero(const void *bytes, size_t len) {
    const unsigned char *first = bytes;
    return len > 0 && first[0] == 0 && memcmp(first, first + 1, len - 1u) == 0;
}

bool keyserve_kit_slots_clean(void) {
    for (size_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        const keyserve_slot *slot = &keyserve_kit_driver.slots[index];
        if (slot->phase != KEYSERVE_BODY && !keyserve_kit_zero(slot->body, sizeof slot->body)) return false;
        if (slot->phase != KEYSERVE_HEAD && !keyserve_kit_zero(slot->head, sizeof slot->head)) return false;
        if (slot->phase == KEYSERVE_FREE && !keyserve_kit_zero(slot, sizeof *slot)) return false;
    }
    return keyserve_kit_zero(&keyserve_kit_driver.work, sizeof keyserve_kit_driver.work);
}
