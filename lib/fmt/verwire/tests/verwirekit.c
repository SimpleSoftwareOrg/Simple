#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/verwire/tests/verwirekit.h"
#include "lib/sim/testfit/testfit.h"

enum { HEAD_BYTES = 24, BODY_SUM_PLACE = 16, HEAD_SUM_PLACE = 20, NEW_DIGEST_FIRST = 101 };

#define VERWIREKIT_PLACE {.offset = 4096, .group = 7, .sum = 0x01020304}

static uint8_t counted[VERWIREKIT_COUNTED];
static const uint8_t name[] = "demo_tally";

static const uint32_t fixed_parts[VERWIRE_TYPES] = {0, 72, 24, 0, 24, 8, 24, 24, 72, 8};
static const uint32_t part_places[VERWIRE_TYPES] = {0, 0, 72, 0, 72, 96, 104, 128, 152, 224};

static const verwire_message samples[VERWIRE_TYPES] = {
    [VERWIRE_HELLO] = {.type = VERWIRE_HELLO, .body.hello.contract = 1, .tail = name, .tail_bytes = sizeof name - 1},
    [VERWIRE_FEED] = {.type = VERWIRE_FEED, .number = 42, .body.place = VERWIREKIT_PLACE},
    [VERWIRE_STEP] = {.type = VERWIRE_STEP, .number = 42, .tail = counted, .tail_bytes = VERWIREKIT_COUNTED},
    [VERWIRE_CLOSED] = {.type = VERWIRE_CLOSED, .body.place = VERWIREKIT_PLACE},
    [VERWIRE_ASK] = {.type = VERWIRE_ASK, .number = 43, .body.ask.wait_us = 2000, .tail = counted, .tail_bytes = VERWIREKIT_COUNTED / 2},
    [VERWIRE_ANSWER] = {.type = VERWIRE_ANSWER, .number = 43, .body.answer = {.old_ns = 10500, .new_ns = 11000, .verdict = VERWIRE_WANTED},
                        .tail = counted, .tail_bytes = VERWIREKIT_COUNTED},
    [VERWIRE_DIFFERS] = {.type = VERWIRE_DIFFERS, .number = 43, .body.differs = {.old_value = 40, .new_value = 55, .kind = 4097, .field = 3}},
    [VERWIRE_FIGURES] = {.type = VERWIRE_FIGURES, .body.figures = {.steps = 1000, .due = 30, .wanted = 20, .wrong = 1, .old_ns = 10500,
                                                                   .new_ns = 11000, .processor_us = 900, .memory_bytes = 3200000, .errors = 2}},
    [VERWIRE_BYE] = {.type = VERWIRE_BYE, .body.bye.farewell = VERWIRE_NOT_STORED},
};

static void count_up(uint8_t *into, uint32_t count, uint32_t first) {
    for (uint32_t place = 0; place < count; place++) {
        into[place] = testfit_low_u8(first + place);
    }
}

uint32_t verwirekit_fixed(uint32_t type) {
    return type < VERWIRE_TYPES ? fixed_parts[type] : 0;
}

void verwirekit_sample(verwire_type type, verwire_message *message) {
    count_up(counted, VERWIREKIT_COUNTED, 1);
    memcpy(message, &samples[type], sizeof *message);
    if (type == VERWIRE_HELLO) {
        count_up(message->body.hello.old_digest, VERWIRE_DIGEST_BYTES, 1);
        count_up(message->body.hello.new_digest, VERWIRE_DIGEST_BYTES, NEW_DIGEST_FIRST);
    }
}

static uint32_t sum_bit_by_bit(const uint8_t *bytes, uint32_t length) {
    uint32_t sum = UINT32_MAX;
    for (uint32_t place = 0; place < length; place++) {
        sum ^= bytes[place];
        for (uint32_t bit = 0; bit < 8; bit++) {
            sum = (sum >> 1) ^ ((sum & 1u) != 0u ? 0x82F63B78u : 0u);
        }
    }
    return sum ^ UINT32_MAX;
}

uint32_t verwirekit_seal(uint8_t *bytes, const verwirekit_head *head, uint32_t body) {
    uint32_t sum = sum_bit_by_bit(bytes + HEAD_BYTES, body);
    memcpy(bytes, head, sizeof *head);
    memcpy(bytes + BODY_SUM_PLACE, &sum, sizeof sum);
    sum = sum_bit_by_bit(bytes, HEAD_SUM_PLACE);
    memcpy(bytes + HEAD_SUM_PLACE, &sum, sizeof sum);
    return HEAD_BYTES + body;
}

uint32_t verwirekit_force(const verwire_message *message, uint8_t *bytes) {
    uint32_t fixed = verwirekit_fixed(message->type);
    uint32_t body = fixed + message->tail_bytes;
    const verwirekit_head head = {.length = HEAD_BYTES + body, .type = message->type & UINT16_MAX, .number = message->number};
    memcpy(bytes + HEAD_BYTES, (const uint8_t *)&message->body + part_places[message->type], fixed);
    if (message->tail_bytes > 0) {
        memcpy(bytes + HEAD_BYTES + fixed, message->tail, message->tail_bytes);
    }
    return verwirekit_seal(bytes, &head, body);
}

bool verwirekit_same(const verwire_message *left, const verwire_message *right) {
    if (left->type != right->type || left->number != right->number || left->tail_bytes != right->tail_bytes) {
        return false;
    }
    if (memcmp(&left->body, &right->body, sizeof left->body) != 0) {
        return false;
    }
    return left->tail_bytes == 0 ? left->tail == right->tail : memcmp(left->tail, right->tail, left->tail_bytes) == 0;
}

bool verwirekit_zeros(const verwire_message *message) {
    static const verwire_message zeros;
    return memcmp(message, &zeros, sizeof zeros) == 0;
}
