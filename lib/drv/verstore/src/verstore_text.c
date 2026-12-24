#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/verstore/src/verstore_parts.h"

enum { NIBBLE_BITS = 4, NIBBLE_MASK = 0xF, FIRST_PRINTED = 0x20, LAST_PRINTED = 0x7E };

static const char digits[] = "0123456789abcdef";

static const char *const acts[] = {"", "order", "change", "back", "bar", "freeze"};

static const char *const results[] = {"done",    "refused", "not_whole", "no_current", "too_large",     "argument", "no_room",
                                      "failed",  "named",   "absent",    "bad_table",  "bad_journal",   "closed"};

static const char *const roles[] = {"loose", "current", "kept"};

static const char *const states[] = {"unread", "whole", "damaged", "missing"};

_Static_assert(sizeof acts / sizeof acts[0] == VERSTORE_FREEZE + 1, "a word for each act");
_Static_assert(sizeof results / sizeof results[0] == VERSTORE_CLOSED + 1, "a word for each result");
_Static_assert(sizeof roles / sizeof roles[0] == VERSTORE_KEPT + 1, "a word for each role");
_Static_assert(sizeof states / sizeof states[0] == VERSTORE_MISSING + 1, "a word for each state");

core_str_t verstore_hex(char text[VERSTORE_HEX_BYTES], const uint8_t digest[SHA256_BYTES]) {
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        text[2u * index] = digits[digest[index] >> NIBBLE_BITS];
        text[2u * index + 1u] = digits[digest[index] & NIBBLE_MASK];
    }
    text[VERSTORE_HEX] = '\0';
    return (core_str_t){text, VERSTORE_HEX};
}

bool verstore_unhex(uint8_t digest[SHA256_BYTES], core_str_t text) {
    char again[VERSTORE_HEX_BYTES];
    if (text.len != VERSTORE_HEX) return false;
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        const int high = core_parse_hex_nibble(text.ptr[2u * index]);
        const int low = core_parse_hex_nibble(text.ptr[2u * index + 1u]);
        if (high < 0 || low < 0) return false;
        digest[index] = (high << NIBBLE_BITS | low) & UINT8_MAX;
    }
    return core_str_eq(verstore_hex(again, digest), text);
}

bool verstore_knows(verstore_act act) {
    return act >= VERSTORE_ORDER && act <= VERSTORE_FREEZE;
}

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
    core_buf_put_char(into, ' ');
}

static void put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_u64(into, number);
    core_buf_put_char(into, ' ');
}

static void put_digest(core_buf_t *into, const uint8_t *digest) {
    char text[VERSTORE_HEX_BYTES];
    if (digest == NULL) core_buf_put_char(into, '-');
    if (digest != NULL) core_buf_put_str(into, verstore_hex(text, digest));
}

static void put_reason(core_buf_t *into, core_str_t reason) {
    for (size_t index = 0; index < reason.len && index < VERSTORE_REASON_BYTES; index++) {
        const unsigned char byte = (unsigned char)reason.ptr[index];
        const bool plain = byte >= FIRST_PRINTED && byte <= LAST_PRINTED;
        core_buf_put(into, plain ? &reason.ptr[index] : "?", 1);
    }
}

size_t verstore_line(char line[VERSTORE_LINE_BYTES], uint64_t number, const verstore_note *note, verstore_rc result) {
    core_buf_t into;
    (void)core_buf_init(&into, line, VERSTORE_LINE_BYTES);
    put_number(&into, number);
    put_number(&into, note->time_ms);
    put_word(&into, acts[note->act]);
    put_word(&into, results[result]);
    put_number(&into, note->who);
    put_digest(&into, note->digest);
    core_buf_put_char(&into, ' ');
    put_reason(&into, note->reason);
    core_buf_put_char(&into, '\n');
    return core_buf_len(&into);
}

size_t verstore_row(char text[VERSTORE_ROW_BYTES], const verstore_version *row) {
    core_buf_t into;
    (void)core_buf_init(&into, text, VERSTORE_ROW_BYTES);
    put_word(&into, roles[row->role]);
    put_word(&into, states[row->state]);
    put_number(&into, row->bytes);
    put_digest(&into, row->digest);
    core_buf_put_char(&into, '\n');
    return core_buf_len(&into);
}
