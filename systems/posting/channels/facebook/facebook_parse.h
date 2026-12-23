#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_PARSE_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/chan_whose/chan_whose.h"
#include "systems/posting/channels/facebook/facebook_common.h"

enum {
    FACEBOOK_PARSE_SCRATCH_BYTES = 256,
    FACEBOOK_CHECK_ROWS = 10
};

typedef struct facebook_parse_input {
    uint64_t go_seq;
    int64_t call_start_us;
    uint32_t retry_after_s;
    uint16_t operation;
    uint16_t http_status;
    uint8_t driver_outcome;
    uint8_t exchanged;
    bool is_photo;
    uint8_t prefix_bytes;
    uint8_t prefix[FACEBOOK_CHECK_PREFIX_BYTES];
    core_str_t body;
    chan_whose_look look;
    core_str_t page;
    bool by_name;
    bool is_moved;
} facebook_parse_input;

typedef struct facebook_parse_work {
    jpull_t pull;
    unsigned char scratch[FACEBOOK_PARSE_SCRATCH_BYTES];
    char error_message[FACEBOOK_ERROR_MSG_MAX_BYTES];
    uint16_t error_message_bytes;
    uint8_t reserved[6];
} facebook_parse_work;

typedef struct facebook_parse_output {
    outcall_result result;
    channels_done_arg done_arg;
    char error_message[FACEBOOK_ERROR_MSG_MAX_BYTES];
    uint16_t error_message_bytes;
    uint8_t reserved[6];
} facebook_parse_output;

void facebook_parse_answer(const facebook_parse_input *input, facebook_parse_work *work, facebook_parse_output *out);

#endif
