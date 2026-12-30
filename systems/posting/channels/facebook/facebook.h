#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/facebook/facebook_common.h"
#include "systems/posting/channels/facebook/facebook_parse.h"
#include "systems/posting/channels/facebook/facebook_request.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    FACEBOOK_BOOK_SLOTS = 4
};

typedef struct facebook_book_entry {
    uint64_t go_seq;
    int64_t reserved_start;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint16_t operation;
    uint8_t is_photo;
    uint8_t answered;
    uint8_t channel;
    uint8_t prefix_bytes;
    uint8_t reserved[6];
    uint8_t prefix[FACEBOOK_CHECK_PREFIX_BYTES];
} facebook_book_entry;

typedef struct facebook_book {
    facebook_book_entry entries[FACEBOOK_BOOK_SLOTS];
    uint32_t next_slot;
    uint32_t reserved;
} facebook_book;

typedef struct facebook_state {
    facebook_book book;
} facebook_state;

typedef struct facebook_scratch {
    facebook_request_work request;
    facebook_request_input req_input;
    facebook_request_result req_built;
    facebook_parse_work parse;
    facebook_parse_output parsed;
    posting_content_view view_room;
    channels_call_arg call_arg;
    char safe_refusal[CHANNELS_REFUSAL_TEXT_MAX];
} facebook_scratch;

_Static_assert(sizeof(facebook_book_entry) == 112, "facebook_book_entry is 112 bytes");
_Static_assert(sizeof(facebook_book) == 456, "facebook_book is 456 bytes");

extern const ev_module facebook_module;

#endif
