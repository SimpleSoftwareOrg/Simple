#ifndef SYSTEMS_DESK_SHARED_CLUB_CALLS_PARSE_CLUB_CALLS_PARSE_H
#define SYSTEMS_DESK_SHARED_CLUB_CALLS_PARSE_CLUB_CALLS_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { CLUB_OP_CLAIM = 1, CLUB_OP_REPORT = 2, CLUB_OP_RENEW = 3, CLUB_OP_MAX = 3 };
enum {
    CLUB_VERDICT_NONE = 0, CLUB_VERDICT_NO_JOB = 1, CLUB_VERDICT_JOB = 2, CLUB_VERDICT_BAD_JOB = 3,
    CLUB_VERDICT_ACKED = 4, CLUB_VERDICT_LEASE_LOST = 5, CLUB_VERDICT_JOB_UNKNOWN = 6,
    CLUB_VERDICT_NOT_ALLOWED = 7, CLUB_VERDICT_RENEWED = 8, CLUB_VERDICT_REFUSED = 9,
    CLUB_VERDICT_NOT_SENDABLE = 10
};
enum {
    CLUB_BAD_NONE = 0, CLUB_BAD_JSON = 1, CLUB_BAD_MISSING = 2, CLUB_BAD_RANGE = 3,
    CLUB_BAD_UNKNOWN_FIELD = 4, CLUB_BAD_DUPLICATE = 5, CLUB_BAD_TYPE = 6, CLUB_BAD_HEX = 7, CLUB_BAD_MIXED_TEXT = 8
};
enum {
    CLUB_WHY_NONE = 0, CLUB_WHY_OTHER = 1, CLUB_WHY_WITHDRAWN = 2, CLUB_WHY_CANCELLED = 3, CLUB_WHY_MOVED = 4,
    CLUB_WHY_EVENT_GONE = 5, CLUB_WHY_EVENT_OVER = 6, CLUB_WHY_NOT_PUBLIC = 7, CLUB_WHY_NOT_APPROVED = 8,
    CLUB_WHY_CHANGED = 9, CLUB_WHY_CHANNEL_OFF = 10, CLUB_WHY_CLOSED = 11, CLUB_WHY_NOT_KNOWN = 12
};
enum {
    CLUB_CALLS_ID_BYTES = 16, CLUB_CALLS_HASH_BYTES = 32, CLUB_CALLS_TEXT_MAX = 8192,
    CLUB_CALLS_IMAGES_MAX = 4, CLUB_CALLS_IMAGE_LEN_MAX = 16777216, CLUB_CALLS_FLAG_MASK = 3
};
enum {
    CLUB_PARSE_TEXT_MAX = 32768, CLUB_PARSE_JSON_SCRATCH = 8192,
    CLUB_PARSE_WORK_BYTES = CLUB_PARSE_TEXT_MAX + CLUB_PARSE_JSON_SCRATCH,
    CLUB_PARSE_OUT_ROOM = 512
};

typedef struct club_calls_image_ref {
    uint8_t blob_hash[CLUB_CALLS_HASH_BYTES];
    uint32_t byte_len;
    uint8_t reserved[4];
} club_calls_image_ref;

typedef struct club_calls_job {
    uint8_t job_id[CLUB_CALLS_ID_BYTES], pub_id[CLUB_CALLS_ID_BYTES];
    uint8_t playbook_hash[CLUB_CALLS_HASH_BYTES], content_hash[CLUB_CALLS_HASH_BYTES];
    uint8_t text_hash[CLUB_CALLS_HASH_BYTES], text_blob_hash[CLUB_CALLS_HASH_BYTES];
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t text_bytes;
    uint16_t site_id;
    uint8_t flags, image_count, has_text_blob;
    club_calls_image_ref images[CLUB_CALLS_IMAGES_MAX];
} club_calls_job;

typedef struct club_calls_done_arg {
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint8_t job_id[CLUB_CALLS_ID_BYTES];
    uint8_t verdict;
    uint8_t bad_detail;
    uint8_t has_bad_ids;
    uint8_t reserved[13];
} club_calls_done_arg;

typedef struct club_calls_outer_out {
    core_str_t text;
    uint8_t is_error;
    uint8_t rpc_error;
    uint8_t err_code;
    uint8_t reserved[5];
} club_calls_outer_out;

typedef struct club_calls_inner_in {
    core_str_t text;
    unsigned char *scratch;
    size_t scratch_cap;
    uint16_t operation;
    uint8_t reserved[6];
} club_calls_inner_in;

__attribute__((warn_unused_result)) uint8_t club_calls_u8_of(uint32_t value);
__attribute__((warn_unused_result)) uint16_t club_calls_u16_of(uint32_t value);
__attribute__((warn_unused_result)) uint32_t club_calls_u32_of(size_t value);
__attribute__((warn_unused_result)) bool club_calls_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint8_t club_calls_classify_error(core_str_t text);
__attribute__((warn_unused_result)) uint8_t club_calls_refusal_why(core_str_t text);
__attribute__((warn_unused_result)) bool club_calls_json_parse_outer(core_str_t body, unsigned char *text_room, size_t text_cap,
                                                                     club_calls_outer_out *outer);
__attribute__((warn_unused_result)) bool club_calls_json_parse_inner(const club_calls_inner_in *input, club_calls_done_arg *done,
                                                                     club_calls_job *job);

#endif
