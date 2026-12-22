#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_REQUEST_POSTING_REQUEST_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_REQUEST_POSTING_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

typedef struct posting_request_edit {
    editorial_posting_edit_blob event;
    core_str_t text;
    bool given_inline;
} posting_request_edit;

typedef struct posting_request_pair {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t content_hash[EDITORIAL_HASH_BYTES];
} posting_request_pair;

typedef struct posting_request_period {
    int64_t from_utc;
    int64_t to_utc;
    size_t count;
} posting_request_period;

bool posting_request_read_edit(args_reader *reader, posting_request_edit *input, uint8_t *out_reason);
bool posting_request_text_not_utf8(core_str_t args, core_arena_t *arena);
bool posting_request_read_pair(args_reader *reader, posting_request_pair *pair);
bool posting_request_read_period(args_reader *reader, posting_request_pair pairs[POSTING_APPROVE_PERIOD_MAX],
                                 posting_request_period *period, uint8_t *out_reason);
bool posting_request_has_post(const posting_request_pair *pairs, size_t count, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_request_read_note(args_reader *reader, editorial_note_wanted *event, core_str_t *note, uint8_t *out_reason);

_Static_assert(sizeof(posting_request_pair) == 48, "posting_request_pair is 48 bytes");

#endif
