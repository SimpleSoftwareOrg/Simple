#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_PARSE_PART_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_PARSE_PART_H

#include <stdint.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/posting/channels/viber/viber_parse.h"

enum {
    VIBER_JSON_SCRATCH = 256
};

typedef struct viber_scan {
    uint32_t status_code;
    uint32_t depth;
    uint8_t status_seen;
    uint8_t message_seen;
    uint8_t token_seen;
    uint8_t host_seen;
    uint8_t bad_shape;
    uint8_t token_bytes;
    uint8_t message_bytes;
    uint8_t active_key;
    char message_token[VIBER_TOKEN_DIGITS_MAX + 1];
    char status_message[VIBER_STATUS_MSG_MAX + 1];
} viber_scan;

typedef struct viber_parse_work {
    jpull_t parser;
    viber_scan scan;
    viber_parsed parsed;
    char json_scratch[VIBER_JSON_SCRATCH];
    char safe_refusal[CHANNELS_REFUSAL_TEXT_MAX];
} viber_parse_work;

typedef struct viber_status_row {
    uint32_t code;
    uint8_t outcome;
    const char *sentence;
} viber_status_row;

__attribute__((warn_unused_result)) const viber_status_row *viber_status_row_of(uint32_t code);

_Static_assert(sizeof(viber_parse_work) <= VIBER_PARSE_SCRATCH_BYTES, "viber_parse_work fits scratch");

#endif
