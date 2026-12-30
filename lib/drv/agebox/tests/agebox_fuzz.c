#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/agebox/tests/agebox_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    FUZZ_HEAD_BYTES = 5,
    FUZZ_MAX_CHUNKS = 32,
    FUZZ_CHUNK_MOST = 256,
    FUZZ_OUT_MOST = FUZZ_MAX_CHUNKS * FUZZ_CHUNK_MOST,
    FUZZ_HEADER_BYTES = 22
};

static const char fuzz_header[] = "age-encryption.org/v1\n";
static const char fuzz_signs[] = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
static unsigned char fuzz_output[FUZZ_OUT_MOST];
static unsigned char fuzz_room[FUZZ_OUT_MOST];
static simproc_chunk fuzz_chunks[FUZZ_MAX_CHUNKS];

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t fuzz_build_output(const uint8_t *data, size_t size, bool add_header, size_t limit) {
    size_t used = 0;
    size_t rest = size - FUZZ_HEAD_BYTES;
    if (add_header) {
        size_t take = limit < FUZZ_HEADER_BYTES ? limit : FUZZ_HEADER_BYTES;
        memcpy(fuzz_output, fuzz_header, take);
        used = take;
    }
    if (rest > limit - used) {
        rest = limit - used;
    }
    if (rest > 0u) {
        memcpy(fuzz_output + used, data + FUZZ_HEAD_BYTES, rest);
        used += rest;
    }
    return used;
}

static uint32_t fuzz_make_chunks(size_t total, size_t per_chunk) {
    uint32_t count = 0;
    size_t offset = 0;
    while (offset < total && count < FUZZ_MAX_CHUNKS) {
        size_t left = total - offset;
        size_t take = left < per_chunk ? left : per_chunk;
        fuzz_chunks[count] = (simproc_chunk){0, fuzz_output + offset, (uint32_t)take, PPROC_STDOUT};
        offset += take;
        count++;
    }
    return count;
}

static agebox_rc fuzz_expected(bool locking, int32_t exit_code, uint64_t end_ms, size_t total) {
    if (end_ms > AGEBOX_WAIT_MS) {
        return AGEBOX_TOO_LATE;
    }
    if (exit_code != 0) {
        return AGEBOX_REFUSED;
    }
    if (locking && (total < FUZZ_HEADER_BYTES || memcmp(fuzz_output, fuzz_header, FUZZ_HEADER_BYTES) != 0)) {
        return AGEBOX_OTHER_FORM;
    }
    return AGEBOX_OK;
}

static bool fuzz_valid_opener(const uint8_t *data, size_t size) {
    if (size < 8u || size > AGEBOX_OPENER_BYTES) {
        return false;
    }
    if (memcmp(data, "age1pq1", 7) != 0) {
        return false;
    }
    for (size_t index = 7; index < size; index++) {
        if (data[index] == 0u || strchr(fuzz_signs, (char)data[index]) == NULL) {
            return false;
        }
    }
    return true;
}

static void fuzz_verify_result(agebox_rc got, agebox_rc want, const agebox_room *room, size_t total) {
    fuzz_require(got == want);
    if (want == AGEBOX_OK) {
        fuzz_require(room->len == total && memcmp(room->bytes, fuzz_output, total) == 0);
        return;
    }
    fuzz_require(room->len == 0u && agebox_kit_zero(fuzz_room, sizeof fuzz_room));
}

static void fuzz_check_call(const uint8_t *data, size_t size) {
    bool locking = (data[0] & 1u) == 0u;
    size_t per_chunk = (size_t)data[4] + 1u;
    size_t total = fuzz_build_output(data, size, locking && (data[0] & 2u) != 0u, per_chunk * FUZZ_MAX_CHUNKS);
    uint64_t end_ms = (uint64_t)data[2] * 64u;
    simproc_program prog = {
        .path = "/sim/age",
        .chunks = fuzz_chunks,
        .chunk_count = fuzz_make_chunks(total, per_chunk),
        .end = SIMPROC_EXITS,
        .code = data[1],
        .end_ms = end_ms,
        .reads_input = true,
    };
    agebox_kit_state *kit = agebox_kit_begin(data[3]);
    agebox_room room = {fuzz_room, sizeof fuzz_room, 0};
    agebox_openers openers = agebox_kit_three();
    agebox_rc got;
    memset(fuzz_room, 0, sizeof fuzz_room);
    agebox_kit_add_program(&prog);
    fuzz_require(agebox_kit_init() == AGEBOX_OK);
    got = locking ? agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room)
                  : agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room);
    fuzz_verify_result(got, fuzz_expected(locking, data[1], end_ms, total), &room, total);
}

static void fuzz_check_opener(const uint8_t *data, size_t size) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    core_str_t row = {(const char *)data, size};
    agebox_openers openers = {&row, 1};
    agebox_room room = {fuzz_room, sizeof fuzz_room, 0};
    bool valid = fuzz_valid_opener(data, size);
    agebox_rc got;
    agebox_kit_add_defaults();
    fuzz_require(agebox_kit_init() == AGEBOX_OK);
    got = agebox_lock(&kit->box, (core_str_t){NULL, 0}, &openers, &room);
    fuzz_require(valid ? got == AGEBOX_OK : got == AGEBOX_BAD_OPENER);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD_BYTES) {
        return 0;
    }
    fuzz_check_call(data, size);
    fuzz_check_opener(data, size);
    return 0;
}
