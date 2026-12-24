#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/attemptfile/src/attemptfile_rules.h"
#include "lib/fmt/sha256/sha256.h"

enum { ATTEMPTFILE_VERSION = 1, ATTEMPTFILE_CLOSED = 4 };

typedef struct attemptfile_body {
    uint32_t head[2];
    size_t bytes;
} attemptfile_body;

static const attemptfile_body attemptfile_spec_body = {{ATTEMPTFILE_VERSION, ATTEMPTFILE_SPEC}, sizeof(attemptfile_spec)};
static const attemptfile_body attemptfile_started_body = {{ATTEMPTFILE_VERSION, ATTEMPTFILE_STARTED}, sizeof(attemptfile_started)};
static const attemptfile_body attemptfile_end_body = {{ATTEMPTFILE_VERSION, ATTEMPTFILE_END}, sizeof(attemptfile_end)};
static const attemptfile_body attemptfile_closed_body = {{ATTEMPTFILE_VERSION, ATTEMPTFILE_CLOSED}, sizeof(attemptfile_closed)};

_Static_assert((int)ATTEMPTFILE_DIGEST_BYTES == (int)SHA256_BYTES, "the checksum is a SHA-256");
_Static_assert(sizeof(uint32_t[2]) + sizeof(attemptfile_spec) + SHA256_BYTES == ATTEMPTFILE_SPEC_BYTES, "size of a spec");
_Static_assert(sizeof(uint32_t[2]) + sizeof(attemptfile_started) + SHA256_BYTES == ATTEMPTFILE_STARTED_BYTES, "size of a start");
_Static_assert(sizeof(uint32_t[2]) + sizeof(attemptfile_end) + SHA256_BYTES == ATTEMPTFILE_END_BYTES, "size of an end");
_Static_assert(sizeof(uint32_t[2]) + sizeof(attemptfile_closed) + SHA256_BYTES == ATTEMPTFILE_CLOSED_BYTES, "size of the list");
_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the numbers of a record are little-endian");

static bool attemptfile_seal(uint8_t *bytes, const attemptfile_body *body, const void *record) {
    size_t summed = sizeof body->head + body->bytes;
    memcpy(bytes, body->head, sizeof body->head);
    memcpy(bytes + sizeof body->head, record, body->bytes);
    return sha256_of(bytes, summed, bytes + summed);
}

static bool attemptfile_unseal(core_str_t text, const attemptfile_body *body, void *record) {
    uint8_t sum[SHA256_BYTES];
    size_t summed = sizeof body->head + body->bytes;
    memset(record, 0, body->bytes);
    if (text.len != summed + sizeof sum || !sha256_of(text.ptr, summed, sum)) {
        return false;
    }
    if (memcmp(sum, text.ptr + summed, sizeof sum) != 0 || memcmp(body->head, text.ptr, sizeof body->head) != 0) {
        return false;
    }
    memcpy(record, text.ptr + sizeof body->head, body->bytes);
    return true;
}

static bool attemptfile_kept(bool valid, void *record, size_t bytes) {
    if (!valid) {
        memset(record, 0, bytes);
    }
    return valid;
}

static bool attemptfile_end_valid(const attemptfile_end *end) {
    return attemptfile_key_valid(&end->key) && end->cause >= ATTEMPTFILE_CAUSE_EXIT && end->cause <= ATTEMPTFILE_CAUSE_LOST;
}

bool attemptfile_spec_write(uint8_t bytes[ATTEMPTFILE_SPEC_BYTES], const attemptfile_spec *spec) {
    return attemptfile_key_valid(&spec->key) && attemptfile_seal(bytes, &attemptfile_spec_body, spec);
}

bool attemptfile_spec_read(core_str_t text, attemptfile_spec *spec) {
    return attemptfile_unseal(text, &attemptfile_spec_body, spec) && attemptfile_kept(attemptfile_key_valid(&spec->key), spec, sizeof *spec);
}

bool attemptfile_started_write(uint8_t bytes[ATTEMPTFILE_STARTED_BYTES], const attemptfile_started *started) {
    return attemptfile_key_valid(&started->key) && attemptfile_seal(bytes, &attemptfile_started_body, started);
}

bool attemptfile_started_read(core_str_t text, attemptfile_started *started) {
    return attemptfile_unseal(text, &attemptfile_started_body, started)
        && attemptfile_kept(attemptfile_key_valid(&started->key), started, sizeof *started);
}

bool attemptfile_end_write(uint8_t bytes[ATTEMPTFILE_END_BYTES], const attemptfile_end *end) {
    return attemptfile_end_valid(end) && attemptfile_seal(bytes, &attemptfile_end_body, end);
}

bool attemptfile_end_read(core_str_t text, attemptfile_end *end) {
    return attemptfile_unseal(text, &attemptfile_end_body, end) && attemptfile_kept(attemptfile_end_valid(end), end, sizeof *end);
}

bool attemptfile_closed_write(uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES], const attemptfile_closed *closed) {
    return attemptfile_closed_valid(closed) && attemptfile_seal(bytes, &attemptfile_closed_body, closed);
}

bool attemptfile_closed_read(core_str_t text, attemptfile_closed *closed) {
    return attemptfile_unseal(text, &attemptfile_closed_body, closed)
        && attemptfile_kept(attemptfile_closed_valid(closed), closed, sizeof *closed);
}
