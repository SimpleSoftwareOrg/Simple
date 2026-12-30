#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_IN_REVIEWS_IN_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_IN_REVIEWS_IN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

enum {
    REVIEWS_IN_SCRATCH_BYTES = 49152,
    REVIEWS_IN_TEXT_SCRATCH = 16384,
    REVIEWS_IN_REQUEST_BUDGET_MS = OUTCALL_BUDGET_MAX_MS,
    REVIEWS_IN_RETRY_FALLBACK_S = 30,
    REVIEWS_IN_SECONDS_PER_DAY = 86400,
    REVIEWS_IN_HTTP_OK = 200,
    REVIEWS_IN_HTTP_BAD_REQUEST = 400,
    REVIEWS_IN_HTTP_UNAUTHORIZED = 401,
    REVIEWS_IN_HTTP_FORBIDDEN = 403,
    REVIEWS_IN_HTTP_NOT_FOUND = 404,
    REVIEWS_IN_HTTP_LIMITED = 429,
    REVIEWS_IN_HTTP_SERVER_MIN = 500,
    REVIEWS_IN_HTTP_SERVER_MAX = 599
};

enum {
    REVIEWS_IN_DRIVER_ANSWERED = 0,
    REVIEWS_IN_DRIVER_UNREACHABLE = 1,
    REVIEWS_IN_DRIVER_TLS = 2,
    REVIEWS_IN_DRIVER_TIMEOUT = 3,
    REVIEWS_IN_DRIVER_TOO_LARGE = 4,
    REVIEWS_IN_DRIVER_BAD_ANSWER = 5,
    REVIEWS_IN_DRIVER_NO_SECRET = 6,
    REVIEWS_IN_DRIVER_BUSY = 7,
    REVIEWS_IN_DRIVER_NO_ROOM = 8,
    REVIEWS_IN_DRIVER_AGAIN = 9
};

typedef struct reviews_in_arg {
    uint8_t page_index;
    uint8_t reserved[55];
} reviews_in_arg;

typedef struct reviews_in_done_arg {
    int64_t mark_utc;
    uint32_t mark_nanos;
    uint16_t reviews;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
    uint8_t stopped_reason;
    uint8_t reserved[27];
} reviews_in_done_arg;

typedef struct reviews_in_counts {
    uint16_t reviews;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
} reviews_in_counts;

typedef struct reviews_in_rating_summary {
    uint32_t total_count;
    uint16_t average_milli;
    uint8_t has_rating;
    uint8_t has_total;
} reviews_in_rating_summary;

typedef struct reviews_in_poll {
    int64_t mark_utc;
    int64_t pending_newest_utc;
    int64_t poll_base_utc;
    uint64_t go_seq;
    char page_token[SOURCES_REVIEWS_TOKEN_BYTES_MAX];
    uint32_t mark_nanos;
    uint32_t pending_newest_nanos;
    uint32_t poll_base_nanos;
    uint32_t period_s;
    uint32_t left_s;
    uint32_t last_tick_s;
    uint32_t call;
    uint32_t wake_s;
    uint32_t total_count;
    uint16_t page_token_bytes;
    uint16_t cold_start_days;
    uint16_t average_milli;
    uint16_t last_reviews;
    uint16_t last_accepted;
    uint16_t last_dropped;
    uint16_t last_no_text;
    uint16_t poll_reviews;
    uint16_t poll_accepted;
    uint16_t poll_dropped;
    uint16_t poll_no_text;
    uint8_t has_mark;
    uint8_t has_pending_newest;
    uint8_t poll_base_set;
    uint8_t page_index;
    uint8_t has_rating;
    uint8_t has_total;
    uint8_t in_flight;
    uint8_t poll_active;
    uint8_t refreshed;
    uint8_t refresh_pending;
    uint8_t retry_after_refresh;
    uint8_t stopped_reason;
    uint8_t tick_seen;
    uint8_t go_active;
    uint8_t has_target;
    uint8_t account_bytes;
    uint8_t location_bytes;
    uint8_t target_reserved;
    char account[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    char location[SOURCES_REVIEWS_TARGET_MAX_BYTES];
} reviews_in_poll;

typedef struct reviews_in_state {
    reviews_in_poll poll;
} reviews_in_state;

_Static_assert(sizeof(reviews_in_arg) == OUTCALL_ARG_BYTES, "reviews_in_arg is 56 bytes");
_Static_assert(sizeof(reviews_in_done_arg) == OUTCALL_DONE_ARG_BYTES, "reviews_in_done_arg is 48 bytes");
_Static_assert(sizeof(reviews_in_poll) == 1200, "reviews_in_poll is 1200 bytes");
_Static_assert(sizeof(reviews_in_state) == 1200, "reviews_in_state is 1200 bytes");

extern const ev_module reviews_in_module;

__attribute__((warn_unused_result)) bool reviews_in_mark(const reviews_in_poll *poll, int64_t *out_utc, uint32_t *out_nanos);
__attribute__((warn_unused_result)) reviews_in_counts reviews_in_last_counts(const reviews_in_poll *poll);
__attribute__((warn_unused_result)) bool reviews_in_stopped(const reviews_in_poll *poll, uint8_t *out_reason);
__attribute__((warn_unused_result)) reviews_in_rating_summary reviews_in_summary(const reviews_in_poll *poll);
__attribute__((warn_unused_result)) bool reviews_in_in_flight(const reviews_in_poll *poll);
__attribute__((warn_unused_result)) bool reviews_in_target(const reviews_in_poll *poll, reviews_shared_target *out_target);
__attribute__((warn_unused_result)) bool reviews_in_poll_settings(const reviews_in_poll *poll, sources_reviews_settings *out_settings);

__attribute__((warn_unused_result)) bool reviews_in_thread_hash(core_str_t review_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool reviews_in_sender_hash(core_str_t review_name, uint8_t out_hash[SOURCES_HASH_BYTES]);

#endif
