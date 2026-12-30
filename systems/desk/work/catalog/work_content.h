#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_CONTENT_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_CONTENT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_CONTENT_SCOPE = 2, WORK_CLUB_JOB_CONTENT = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 64,
    WORK_CLUB_FAIL_DETAIL = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 65, WORK_CONTENT_FAILED = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 66,
    WORK_CONTENT_BOUND = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 67, WORK_MEDIA_STAGE_WANTED = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 68,
    WORK_MEDIA_STAGED = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 69, WORK_MEDIA_DIR_SET = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 70,
    WORK_GUEST_BLOB_TYPE_WANTED = WORK_CONTENT_SCOPE * EV_SCOPE_KINDS + 71
};

enum {
    WORK_CONTENT_ID_BYTES = 16, WORK_CONTENT_HASH_BYTES = 32, WORK_CONTENT_IMAGE_HASHES_BYTES = 128, WORK_CONTENT_TEXT_FIELDS_MAX = 9,
    WORK_CONTENT_FIELD_BYTES = 56, WORK_CONTENT_FIELD_TAIL_MAX = 504, WORK_CONTENT_IMAGES_MAX = 4, WORK_CONTENT_IMAGE_BYTES_MAX = 16777216,
    WORK_CONTENT_BLOB_BYTES_MAX = 1048576, WORK_CONTENT_TEXT_MAX = 8192, WORK_MEDIA_DIR_MAX = 128, WORK_CLUB_JOB_CONTENT_BYTES = 152,
    WORK_CLUB_FAIL_DETAIL_BYTES = 40, WORK_CONTENT_FAILED_BYTES = 48, WORK_CONTENT_BOUND_BYTES = 240, WORK_MEDIA_STAGE_WANTED_BYTES = 48,
    WORK_MEDIA_STAGED_BYTES = 48, WORK_MEDIA_DIR_SET_BYTES = 8,
    WORK_GUEST_BLOB_TYPE_WANTED_BYTES = 48
};

enum {
    WORK_FAIL_NONE = 0, WORK_FAIL_BLOB_MISSING = 1, WORK_FAIL_BLOB_HASH_MISMATCH = 2, WORK_FAIL_BLOB_LEN_MISMATCH = 3, WORK_FAIL_BLOB_TOO_LARGE = 4,
    WORK_FAIL_BLOB_FETCH = 5, WORK_FAIL_TEXT_NOT_TYPEABLE = 6, WORK_FAIL_BAD_CONTENT = 7, WORK_FAIL_MEDIA_STAGE = 8, WORK_FAIL_LEASE_LOST = 9,
    WORK_FAIL_MAX = 9
};

enum {
    WORK_MEDIA_ERR_NONE = 0, WORK_MEDIA_ERR_NO_DIR = 1, WORK_MEDIA_ERR_MISSING = 2, WORK_MEDIA_ERR_LENGTH = 3, WORK_MEDIA_ERR_WRITE = 4,
    WORK_MEDIA_ERR_CLEAR = 5,
    WORK_MEDIA_ERR_MAX = 5
};

enum { WORK_CONTENT_QUOTES_BYTES = sizeof "\"\"" - 1, WORK_CONTENT_KEY_EVENTS_MIN = 2 };
enum { WORK_MEDIA_NAME_DIGIT_AT = sizeof "image_" - 1, WORK_MEDIA_NAME_BYTES = WORK_MEDIA_NAME_DIGIT_AT + 1 };

typedef struct work_club_job_content {
    uint8_t job_id[WORK_CONTENT_ID_BYTES]; uint8_t pub_id[WORK_CONTENT_ID_BYTES]; uint8_t playbook_hash[WORK_CONTENT_HASH_BYTES];
    uint8_t content_hash[WORK_CONTENT_HASH_BYTES]; uint8_t text_blob_hash[WORK_CONTENT_HASH_BYTES]; uint64_t lease_seq; uint32_t text_bytes; uint16_t site_id;
    uint8_t flags; uint8_t has_text_blob; uint8_t image_count; uint8_t committed; uint8_t reserved[6];
} work_club_job_content;

typedef struct work_club_fail_detail {
    uint8_t job_id[WORK_CONTENT_ID_BYTES]; uint64_t lease_seq; uint32_t untypeable_count; uint8_t fail_code; uint8_t blob_slot; uint8_t reserved[10];
} work_club_fail_detail;

typedef struct work_content_failed {
    uint8_t job_id[WORK_CONTENT_ID_BYTES]; uint8_t pub_id[WORK_CONTENT_ID_BYTES]; uint64_t lease_seq; uint8_t fail_code; uint8_t blob_slot;
    uint8_t reserved[6];
} work_content_failed;

typedef struct work_content_field {
    uint8_t field_hash[WORK_CONTENT_HASH_BYTES]; uint32_t offset; uint32_t length; uint32_t key_events; uint8_t field_code; uint8_t reserved[11];
} work_content_field;

typedef struct work_content_bound {
    uint8_t job_id[WORK_CONTENT_ID_BYTES]; uint8_t pub_id[WORK_CONTENT_ID_BYTES]; uint8_t content_hash[WORK_CONTENT_HASH_BYTES];
    uint8_t text_blob_hash[WORK_CONTENT_HASH_BYTES]; uint8_t image_hashes[WORK_CONTENT_IMAGE_HASHES_BYTES]; uint16_t field_count; uint8_t has_text_blob;
    uint8_t image_count; uint8_t reserved[12];
} work_content_bound;

typedef struct work_media_stage_wanted {
    uint8_t job_id[WORK_CONTENT_ID_BYTES]; uint8_t pub_id[WORK_CONTENT_ID_BYTES]; uint64_t lease_seq; uint8_t image_count; uint8_t reserved[7];
} work_media_stage_wanted;

typedef struct work_media_staged {
    uint8_t job_id[WORK_CONTENT_ID_BYTES]; uint8_t pub_id[WORK_CONTENT_ID_BYTES]; uint64_t lease_seq; uint8_t succeeded; uint8_t image_count; uint8_t reason;
    uint8_t reserved[5];
} work_media_staged;

typedef struct work_media_dir_set {
    uint16_t path_bytes; uint8_t reserved[6];
} work_media_dir_set;

typedef struct work_guest_blob_type_wanted {
    uint8_t blob_hash[EV_BLOB_HASH_BYTES]; uint32_t offset; uint32_t length; uint32_t key_events; uint16_t site_id; uint8_t field_code; uint8_t reserved;
} work_guest_blob_type_wanted;

extern const ev_entry work_club_job_content_entry;
extern const ev_entry work_club_fail_detail_entry;
extern const ev_entry work_content_failed_entry;
extern const ev_entry work_content_bound_entry;
extern const ev_entry work_media_stage_wanted_entry;
extern const ev_entry work_media_staged_entry;
extern const ev_entry work_media_dir_set_entry;
extern const ev_entry work_guest_blob_type_wanted_entry;

#endif
