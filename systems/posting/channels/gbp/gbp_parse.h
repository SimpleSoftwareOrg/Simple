#ifndef SYSTEMS_POSTING_CHANNELS_GBP_GBP_PARSE_H
#define SYSTEMS_POSTING_CHANNELS_GBP_GBP_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_whose/chan_whose.h"
#include "systems/posting/channels/gbp_common/gbp_common.h"

enum {
    GBP_PARSE_CALLS = 4,
    GBP_PARSE_SCRATCH_BYTES = 6144
};

enum {
    GBP_DRIVER_ANSWERED = 0,
    GBP_DRIVER_UNREACHABLE = 1,
    GBP_DRIVER_TLS = 2,
    GBP_DRIVER_TIMEOUT = 3,
    GBP_DRIVER_TOO_LARGE = 4,
    GBP_DRIVER_BAD_ANSWER = 5,
    GBP_DRIVER_NO_SECRET = 6,
    GBP_DRIVER_BUSY = 7,
    GBP_DRIVER_NO_ROOM = 8,
    GBP_DRIVER_AGAIN = 9,
    GBP_DRIVER_KEY_LOCKED = 12,
    GBP_DRIVER_KEY_AWAY = 13
};

typedef enum gbp_error_kind {
    GBP_ERR_NONE = 0,
    GBP_ERR_UNAUTHENTICATED = 1,
    GBP_ERR_PERMISSION_DENIED = 2,
    GBP_ERR_INVALID_ARGUMENT = 3,
    GBP_ERR_FAILED_PRECONDITION = 4,
    GBP_ERR_NOT_FOUND = 5,
    GBP_ERR_RESOURCE_EXHAUSTED = 6,
    GBP_ERR_SERVER_ERROR = 7,
    GBP_ERR_OTHER = 8
} gbp_error_kind;

typedef struct gbp_parse_book {
    uint64_t go_seq;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint16_t operation;
    uint8_t channel;
    uint8_t answered;
    uint8_t by_name;
    uint8_t reserved[7];
} gbp_parse_book;

typedef struct gbp_parse_state {
    gbp_parse_book calls[GBP_PARSE_CALLS];
} gbp_parse_state;

_Static_assert(sizeof(gbp_parse_book) == 40, "gbp_parse_book is 40 bytes");
_Static_assert(sizeof(gbp_parse_state) == 160, "gbp_parse_state is 160 bytes");

typedef struct gbp_parse_scratch {
    _Alignas(16) unsigned char bytes[GBP_PARSE_SCRATCH_BYTES];
} gbp_parse_scratch;

typedef struct gbp_check_expect {
    core_str_t title;
    core_str_t own_id;
    int64_t call_start_utc;
    chan_whose_look look;
    gbp_civil start_local;
    uint8_t has_start;
    uint8_t is_changed;
    uint8_t reserved[2];
} gbp_check_expect;

typedef struct gbp_asked {
    core_str_t location;
    core_str_t number;
    uint8_t is_moved;
    uint8_t reserved[7];
} gbp_asked;

typedef struct gbp_parse_input {
    outcall_answered answered;
    core_str_t body;
    gbp_check_expect expect;
    const gbp_asked *asked;
    uint16_t operation;
    uint8_t has_expect;
    uint8_t by_name;
    uint8_t is_live;
    uint8_t reserved[3];
} gbp_parse_input;

typedef struct gbp_parsed {
    outcall_result result;
    uint8_t post_state;
    uint8_t error_kind;
    uint8_t refresh_then_retry;
    uint8_t check_later;
    uint8_t gone_absent;
    uint8_t reserved[3];
    uint32_t remote_name_bytes;
    uint32_t search_url_bytes;
    uint32_t message_bytes;
    char remote_name[GBP_REMOTE_NAME_MAX];
    char search_url[GBP_SEARCH_URL_MAX];
    char message[GBP_ERROR_MSG_MAX];
} gbp_parsed;

void gbp_parse_answer(const gbp_parse_input *input, gbp_parse_scratch *scratch, gbp_parsed *parsed);

#endif
