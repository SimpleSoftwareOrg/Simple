#include <string.h>

#include "lib/fmt/keybook/tests/keybook_bench.h"
#include "lib/fmt/sha256/sha256.h"

enum { KEYBOOK_BENCH_TRACE = 4, KEYBOOK_BENCH_SUM = 32 };

static keybook keybook_bench_main_book;
static keybook keybook_bench_second_book;
static uint8_t keybook_bench_bytes[KEYBOOK_FILE_BYTES + 1];
static uint8_t keybook_bench_copy[sizeof(keybook)];
static char keybook_bench_letters[KEYBOOK_BENCH_LONG];
static const char keybook_bench_digits[] = "0123456789";
static char keybook_bench_names[8];

keybook *keybook_bench_book(void) { return &keybook_bench_main_book; }

keybook *keybook_bench_other(void) { return &keybook_bench_second_book; }

uint8_t *keybook_bench_file(void) { return keybook_bench_bytes; }

keybook_by keybook_bench_by(uint64_t person, uint64_t seconds) {
    return (keybook_by){person, seconds, KEYBOOK_SOURCE_PERSON};
}

keybook_rc keybook_bench_set(const char *name, const char *value) {
    keybook_by by = keybook_bench_by(7, 1000);
    return keybook_set(&keybook_bench_main_book, core_str_from_cstr(name), core_str_from_cstr(value), &by);
}

keybook_rc keybook_bench_back(const char *name) {
    keybook_by by = keybook_bench_by(8, 2000);
    return keybook_back(&keybook_bench_main_book, core_str_from_cstr(name), &by);
}

keybook_rc keybook_bench_remove(const char *name) {
    keybook_by by = keybook_bench_by(9, 3000);
    return keybook_remove(&keybook_bench_main_book, core_str_from_cstr(name), &by);
}

core_str_t keybook_bench_run(char letter, size_t len) {
    memset(keybook_bench_letters, letter, sizeof keybook_bench_letters);
    return (core_str_t){keybook_bench_letters, len};
}

bool keybook_bench_value_is(const char *name, const char *want) {
    core_str_t found = keybook_value(&keybook_bench_main_book, core_str_from_cstr(name));
    return found.ptr != NULL && core_str_eq(found, core_str_from_cstr(want));
}

const char *keybook_bench_name(uint32_t index) {
    memcpy(keybook_bench_names, "KEY_00", 7);
    keybook_bench_names[4] = keybook_bench_digits[(index / 10u) % 10u];
    keybook_bench_names[5] = keybook_bench_digits[index % 10u];
    return keybook_bench_names;
}

bool keybook_bench_traces(const keybook *book, char letter) {
    size_t streak = 0;
    memcpy(keybook_bench_copy, book, sizeof keybook_bench_copy);
    for (size_t index = 0; index < sizeof keybook_bench_copy; index++) {
        streak = keybook_bench_copy[index] == (uint8_t)letter ? streak + 1u : 0u;
        if (streak == KEYBOOK_BENCH_TRACE) {
            return true;
        }
    }
    return false;
}

bool keybook_bench_blank(const keybook *book) {
    memcpy(keybook_bench_copy, book, sizeof keybook_bench_copy);
    for (size_t index = 0; index < sizeof keybook_bench_copy; index++) {
        if (keybook_bench_copy[index] != 0) {
            return false;
        }
    }
    return true;
}

void keybook_bench_reseal(uint8_t *bytes) {
    size_t body = KEYBOOK_FILE_BYTES - KEYBOOK_BENCH_SUM;
    if (!sha256_of(bytes, body, bytes + body)) {
        memset(bytes + body, 0, KEYBOOK_BENCH_SUM);
    }
}

keybook_rc keybook_bench_save(void) {
    size_t len = 0;
    return keybook_write(&keybook_bench_main_book, keybook_bench_bytes, KEYBOOK_FILE_BYTES, &len);
}
