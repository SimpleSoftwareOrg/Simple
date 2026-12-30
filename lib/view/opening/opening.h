#ifndef LIB_VIEW_OPENING_OPENING_H
#define LIB_VIEW_OPENING_OPENING_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { OPENING_SLOTS = 16, OPENING_THING_BYTES = 48, OPENING_LIFE_S = 60, OPENING_WAIT_S = 5 };
enum { OPENING_CALL = 1, OPENING_NOTE = 2 };
enum { OPENING_NONE = 0, OPENING_ASKED = 1, OPENING_STORED = 2, OPENING_REFUSED = 3 };

typedef struct opening_slot {
    uint64_t number;
    int64_t until_s;
    uint32_t person;
    uint16_t read;
    uint8_t state;
    uint8_t thing_bytes;
    char thing[OPENING_THING_BYTES];
} opening_slot;

typedef struct opening_key {
    uint32_t person;
    uint16_t read;
    core_str_t thing;
} opening_key;

__attribute__((warn_unused_result)) uint64_t opening_ask(opening_slot *slots, const opening_key *key, uint64_t number, int64_t now_s);
void opening_answered(opening_slot *slots, uint64_t number, bool stored, int64_t now_s);
__attribute__((warn_unused_result)) uint8_t opening_take(opening_slot *slots, const opening_key *key, int64_t now_s);

#endif
