#include <stdlib.h>
#include <string.h>

#include "lib/fmt/keybook/tests/keybook_bench.h"

enum { MODEL_NAMES = 4, MODEL_LETTERS = 26, SCRIPT_STEP = 3, STEP_MOST = 64, KINDS = 3, DAMAGE_BYTES = 4, SUM_BYTES = 32 };

typedef struct keybook_model_key {
    bool held;
    size_t current_len;
    size_t previous_len;
    char current_letter;
    char previous_letter;
} keybook_model_key;

static const char *const model_names[MODEL_NAMES] = {"ALPHA", "BRAVO_TEST", "CHARLIE", "DELTA_2"};

static keybook_model_key model[MODEL_NAMES];
static uint8_t damaged[KEYBOOK_FILE_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void check_read(const uint8_t *data, size_t size) {
    keybook *book = keybook_bench_other();
    keybook_rc found = keybook_read(book, data, size);
    size_t len = 0;
    if (found != KEYBOOK_OK) {
        require(keybook_bench_blank(book));
        return;
    }
    require(keybook_write(book, keybook_bench_file(), KEYBOOK_FILE_BYTES, &len) == KEYBOOK_OK);
    require(len == size && memcmp(keybook_bench_file(), data, size) == 0);
}

static void model_set(size_t key, char letter, size_t len) {
    keybook_model_key *entry = &model[key];
    core_str_t value = keybook_bench_run(letter, len);
    keybook_by by = keybook_bench_by(1, 2);
    bool same = entry->held && entry->current_len == len && entry->current_letter == letter;
    keybook_rc found = keybook_set(keybook_bench_book(), core_str_from_cstr(model_names[key]), value, &by);
    require(found == (same ? KEYBOOK_SAME : KEYBOOK_OK));
    if (!same) {
        *entry = (keybook_model_key){true, len, entry->current_len, letter, entry->current_letter};
    }
}

static void model_back(size_t key) {
    keybook_model_key *entry = &model[key];
    keybook_rc found = keybook_bench_back(model_names[key]);
    if (!entry->held || entry->previous_len == 0) {
        require(found == (entry->held ? KEYBOOK_NO_PREVIOUS : KEYBOOK_ABSENT));
        return;
    }
    require(found == KEYBOOK_OK);
    *entry = (keybook_model_key){true, entry->previous_len, entry->current_len, entry->previous_letter, entry->current_letter};
}

static void model_remove(size_t key) {
    keybook_model_key *entry = &model[key];
    keybook_rc found = keybook_bench_remove(model_names[key]);
    if (!entry->held) {
        require(found == KEYBOOK_ABSENT);
        return;
    }
    require(found == (entry->current_len + entry->previous_len == 0 ? KEYBOOK_SAME : KEYBOOK_OK));
    entry->current_len = 0;
    entry->previous_len = 0;
}

static void model_check(size_t key) {
    const keybook_model_key *entry = &model[key];
    core_str_t name = core_str_from_cstr(model_names[key]);
    core_str_t found = keybook_value(keybook_bench_book(), name);
    require(keybook_holds(keybook_bench_book(), name) == entry->held);
    require(found.len == entry->current_len);
    require(found.len == 0 || (found.ptr[0] == entry->current_letter && found.ptr[found.len - 1u] == entry->current_letter));
}

static void model_step(const uint8_t *step) {
    size_t key = step[0] % MODEL_NAMES;
    size_t kind = (step[0] / MODEL_NAMES) % (KINDS + 1u);
    char letter = (char)('a' + step[1] % MODEL_LETTERS);
    if (kind == 0) {
        model_back(key);
    } else if (kind == 1u) {
        model_remove(key);
    } else {
        model_set(key, letter, 1u + ((size_t)step[2] % 5u) * 255u);
    }
    model_check(key);
}

static void check_script(const uint8_t *data, size_t size) {
    static const uint8_t salt[KEYBOOK_SALT_BYTES] = {3};
    size_t len = 0;
    require(keybook_new(keybook_bench_book(), salt) == KEYBOOK_OK);
    memset(model, 0, sizeof model);
    for (size_t step = 0; step < STEP_MOST && (step + 1u) * SCRIPT_STEP <= size; step++) {
        model_step(data + step * SCRIPT_STEP);
    }
    require(keybook_write(keybook_bench_book(), keybook_bench_file(), KEYBOOK_FILE_BYTES, &len) == KEYBOOK_OK);
    require(keybook_read(keybook_bench_other(), keybook_bench_file(), len) == KEYBOOK_OK);
    require(memcmp(keybook_bench_other(), keybook_bench_book(), sizeof(keybook)) == 0);
}

static void check_damaged(const uint8_t *data, size_t size) {
    if (size < DAMAGE_BYTES) {
        return;
    }
    size_t offset = (data[0] | ((size_t)data[1] << 8u) | ((size_t)data[2] << 16u)) % (KEYBOOK_FILE_BYTES - SUM_BYTES);
    memcpy(damaged, keybook_bench_file(), sizeof damaged);
    damaged[offset] ^= data[3] | 1u;
    check_read(damaged, sizeof damaged);
    keybook_bench_reseal(damaged);
    check_read(damaged, sizeof damaged);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_read(data, size);
    check_script(data, size);
    check_damaged(data, size);
    return 0;
}
