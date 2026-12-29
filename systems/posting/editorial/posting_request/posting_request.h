#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_REQUEST_POSTING_REQUEST_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_REQUEST_POSTING_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

typedef struct posting_request_edit {
    editorial_posting_edit_blob event;
    core_str_t text;
    const json_value_t *events;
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

enum { POSTING_REQUEST_PAGE_MAX = 16, POSTING_REQUEST_OFFSET_MAX = 6144, POSTING_REQUEST_CLEAR_MAX = 11 };

typedef struct posting_request_page {
    uint32_t offset;
    uint16_t limit;
    uint16_t reserved;
} posting_request_page;

typedef struct posting_request_clear {
    uint16_t site_id;
    uint8_t reason;
    uint8_t reserved;
} posting_request_clear;

typedef enum posting_request_time_read {
    POSTING_REQUEST_TIME_OK = 0,
    POSTING_REQUEST_TIME_BAD = 1,
    POSTING_REQUEST_TIME_BOTH = 2
} posting_request_time_read;

typedef struct posting_request_time {
    int64_t due_utc;
    core_str_t local;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t form;
    uint8_t reserved[7];
} posting_request_time;

typedef enum posting_request_outcome {
    POSTING_REQUEST_LOOK = 0,
    POSTING_REQUEST_ONLINE = 1,
    POSTING_REQUEST_SEND_AGAIN = 2,
    POSTING_REQUEST_NOT_ONLINE = 3
} posting_request_outcome;

typedef struct posting_request_resolve {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    core_str_t message;
    core_str_t url;
    posting_request_outcome outcome;
    uint8_t reserved[4];
} posting_request_resolve;

__attribute__((warn_unused_result)) bool posting_request_read_edit(args_reader *reader, posting_request_edit *input, uint8_t *out_reason);
__attribute__((warn_unused_result)) bool posting_request_text_not_utf8(core_str_t args, core_arena_t *arena);
__attribute__((warn_unused_result)) bool posting_request_read_pair(args_reader *reader, posting_request_pair *pair);
__attribute__((warn_unused_result)) bool posting_request_read_period(args_reader *reader, posting_request_pair pairs[POSTING_APPROVE_PERIOD_MAX],
                                                                     posting_request_period *period, uint8_t *out_reason);
__attribute__((warn_unused_result)) bool posting_request_has_post(const posting_request_pair *pairs, size_t count, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_request_in_period(const posting_request_period *period, int64_t utc);
__attribute__((warn_unused_result)) uint32_t posting_request_unlisted(const posts_state *posts, const posting_request_pair *pairs,
                                                                      const posting_request_period *period, size_t count);
__attribute__((warn_unused_result)) bool posting_request_read_note(args_reader *reader, editorial_note_wanted *event, core_str_t *note, uint8_t *out_reason);
__attribute__((warn_unused_result)) bool posting_request_read_nothing(args_reader *reader);
__attribute__((warn_unused_result)) bool posting_request_read_page(args_reader *reader, posting_request_page *page);
__attribute__((warn_unused_result)) bool posting_request_read_post(args_reader *reader, uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_request_read_event(args_reader *reader, uint8_t event_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_request_read_clear(args_reader *reader, posting_request_clear *clear);
__attribute__((warn_unused_result)) posting_request_time_read posting_request_read_time(args_reader *reader, posting_request_time *wish);
__attribute__((warn_unused_result)) bool posting_request_read_resolve(args_reader *reader, posting_request_resolve *resolve);

_Static_assert(sizeof(posting_request_pair) == 48, "posting_request_pair is 48 bytes");

#endif
