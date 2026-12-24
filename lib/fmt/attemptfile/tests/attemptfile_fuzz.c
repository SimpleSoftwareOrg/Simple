#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/attemptfile/tests/attemptkit.h"

enum { FUZZ_HEAD_BYTES = 8, FUZZ_MODEL = 1024 };

static attemptkit_records fuzz_records;
static attemptkit_file fuzz_file;
static attemptkit_file fuzz_again;
static attemptfile_closed fuzz_closed;
static bool fuzz_model[FUZZ_MODEL];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void attemptfuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void attemptfuzz_name(core_str_t input) {
    char name[ATTEMPTFILE_NAME_BYTES];
    attemptfile_key key;
    attemptfile_kind kind;
    if (attemptfile_name_read(input, &key, &kind)) {
        attemptfuzz_require(attemptfile_name_write(name, &key, kind));
        attemptfuzz_require(core_str_eq(core_str_from_cstr(name), input));
    }
}

static void attemptfuzz_read(uint32_t record) {
    if (!attemptkit_read(&fuzz_file, &fuzz_records, record)) {
        attemptfuzz_require(attemptkit_zeros(&fuzz_records, record));
        return;
    }
    attemptfuzz_require(attemptkit_write(&fuzz_again, &fuzz_records, record));
    attemptfuzz_require(fuzz_again.len == fuzz_file.len && memcmp(fuzz_again.bytes, fuzz_file.bytes, fuzz_file.len) == 0);
}

static void attemptfuzz_records(core_str_t input) {
    size_t taken = input.len < ATTEMPTFILE_CLOSED_BYTES ? input.len : ATTEMPTFILE_CLOSED_BYTES;
    for (uint32_t record = 0; record < ATTEMPTKIT_RECORDS; record++) {
        size_t body = attemptkit_length(record) - FUZZ_HEAD_BYTES;
        memset(&fuzz_file, 0, sizeof fuzz_file);
        memcpy(fuzz_file.bytes, input.ptr, taken);
        fuzz_file.len = taken;
        attemptfuzz_read(record);
        memset(&fuzz_file, 0, sizeof fuzz_file);
        fuzz_file.bytes[0] = 1;
        fuzz_file.bytes[FUZZ_HEAD_BYTES / 2] = (uint8_t)(record + 1u);
        memcpy(fuzz_file.bytes + FUZZ_HEAD_BYTES, input.ptr, input.len < body ? input.len : body);
        fuzz_file.len = attemptkit_length(record);
        attemptfuzz_require(attemptkit_seal(&fuzz_file));
        attemptfuzz_read(record);
    }
}

static void attemptfuzz_closed(core_str_t input) {
    memset(&fuzz_closed, 0, sizeof fuzz_closed);
    memset(fuzz_model, 0, sizeof fuzz_model);
    for (size_t place = 0; place + 1u < input.len; place += 2u) {
        attemptfile_key key = {((uint64_t)(uint8_t)input.ptr[place] << 8 | (uint8_t)input.ptr[place + 1u]) % FUZZ_MODEL, 1, 1};
        attemptfuzz_require(attemptfile_close(&fuzz_closed, &key) == (key.seq != 0u));
        fuzz_model[key.seq] = true;
    }
    for (uint64_t seq = 1; seq < FUZZ_MODEL; seq++) {
        attemptfile_key key = {seq, 1, 1};
        bool below = seq <= fuzz_closed.floor.seq;
        attemptfuzz_require(attemptfile_is_closed(&fuzz_closed, &key) == (below || fuzz_model[seq]));
    }
    fuzz_records.closed = fuzz_closed;
    attemptfuzz_require(attemptkit_write(&fuzz_file, &fuzz_records, ATTEMPTKIT_CLOSED));
    attemptfuzz_read(ATTEMPTKIT_CLOSED);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {size == 0u ? "" : (const char *)data, size};
    attemptfuzz_name(input);
    attemptfuzz_records(input);
    attemptfuzz_closed(input);
    return 0;
}
