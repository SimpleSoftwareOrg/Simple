#ifndef SYSTEMS_DESK_WORK_CONTENT_BIND_CONTENT_BIND_H
#define SYSTEMS_DESK_WORK_CONTENT_BIND_CONTENT_BIND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    CBIND_SERVICE = 2,
    CBIND_OP_BLOB = 1,
    CBIND_PHASE_IDLE = 0,
    CBIND_PHASE_FETCHING = 1,
    CBIND_PHASE_STAGING = 2,
    CBIND_VERDICT_NONE = 0,
    CBIND_VERDICT_OK = 1,
    CBIND_VERDICT_FAIL = 2,
    CBIND_REQ_JSON_MAX = 1024,
    CBIND_REQ_PATH_MAX = 192,
    CBIND_REQ_AUTH_MAX = 192,
    CBIND_REQ_BODY_MAX = 1152,
    CBIND_REQ_TAIL_MAX = 2048,
    CBIND_REQ_ARENA_BYTES = CBIND_REQ_JSON_MAX + CBIND_REQ_PATH_MAX + CBIND_REQ_AUTH_MAX + CBIND_REQ_BODY_MAX,
    CBIND_JPULL_SCRATCH = 16384,
    CBIND_REPLY_TEXT_FACTOR = 6,
    CBIND_REPLY_ENVELOPE_MAX = 2048,
    CBIND_REPLY_BODY_MAX = WORK_CONTENT_TEXT_MAX * CBIND_REPLY_TEXT_FACTOR + CBIND_REPLY_ENVELOPE_MAX,
    CBIND_REPLY_WORK_BYTES = WORK_CONTENT_TEXT_MAX * 2,
    CBIND_REPLY_IMAGE_BODY_MAX = WORK_CONTENT_BLOB_BYTES_MAX * CBIND_REPLY_TEXT_FACTOR + CBIND_REPLY_ENVELOPE_MAX,
    CBIND_REPLY_IMAGE_WORK_BYTES = WORK_CONTENT_BLOB_BYTES_MAX * 2,
    CBIND_PARSE_HEAD_BYTES = 1024,
    CBIND_TEXT_ROOM_OFFSET = CBIND_PARSE_HEAD_BYTES,
    CBIND_PARSE_SCRATCH_OFFSET = CBIND_TEXT_ROOM_OFFSET + WORK_CONTENT_TEXT_MAX,
    CBIND_SCRATCH_BYTES = CBIND_TEXT_ROOM_OFFSET + CBIND_REPLY_IMAGE_WORK_BYTES
};

typedef struct cbind_config {
    uint16_t host_bytes;
    uint16_t path_bytes;
    uint16_t secret_name_bytes;
    uint16_t budget_ms;
    uint8_t configured;
    uint8_t reserved[3];
    char host[WORK_CLUB_HOST_MAX + 1];
    char path[WORK_CLUB_PATH_MAX + 1];
    char secret_name[WORK_CLUB_SECRET_MAX + 1];
} cbind_config;

typedef struct cbind_job {
    uint8_t job_id[WORK_CONTENT_ID_BYTES];
    uint8_t pub_id[WORK_CONTENT_ID_BYTES];
    uint8_t playbook_hash[WORK_CONTENT_HASH_BYTES];
    uint8_t content_hash[WORK_CONTENT_HASH_BYTES];
    uint8_t text_blob_hash[WORK_CONTENT_HASH_BYTES];
    uint64_t lease_seq;
    uint32_t text_bytes;
    uint16_t site_id;
    uint8_t flags;
    uint8_t has_text_blob;
    uint8_t image_count;
    uint8_t reserved[7];
    work_club_image_ref images[WORK_CONTENT_IMAGES_MAX];
} cbind_job;

typedef struct cbind_done_arg {
    uint8_t job_id[WORK_CONTENT_ID_BYTES];
    uint64_t lease_seq;
    uint32_t untypeable_count;
    uint8_t verdict;
    uint8_t fail_code;
    uint8_t blob_slot;
    uint8_t reserved[17];
} cbind_done_arg;

typedef struct content_bind_state {
    cbind_config config;
    cbind_job job;
    uint64_t active_go_seq;
    uint32_t next_call;
    uint32_t active_call;
    uint32_t wake_seconds;
    uint8_t phase;
    uint8_t fetch_slot;
    uint8_t fetch_fresh;
    uint8_t call_in_flight;
    uint8_t console_locked;
    uint8_t monitor_down;
    uint8_t has_job;
    uint8_t reserved;
    uint8_t stored_text_hash[WORK_CONTENT_HASH_BYTES];
    uint8_t stored_text_envelope[WORK_CONTENT_HASH_BYTES];
    uint8_t stored_image_hash[WORK_CONTENT_IMAGES_MAX][WORK_CONTENT_HASH_BYTES];
    uint8_t stored_image_envelope[WORK_CONTENT_IMAGES_MAX][WORK_CONTENT_HASH_BYTES];
    uint8_t stored_text_valid;
    uint8_t stored_image_mask;
    uint8_t stored_reserved[6];
} content_bind_state;

typedef struct cbind_text_parsed {
    work_content_field fields[WORK_CONTENT_TEXT_FIELDS_MAX];
    uint16_t field_count;
    uint16_t reserved;
    uint32_t untypeable_count;
} cbind_text_parsed;

typedef struct cbind_key_query {
    const unsigned char *slice;
    uint32_t slice_len;
    uint32_t key_index;
    unsigned char *scratch;
    size_t scratch_cap;
} cbind_key_query;

typedef struct cbind_reply_parsed {
    core_str_t text;
    uint8_t is_error;
    uint8_t reserved[7];
} cbind_reply_parsed;

_Static_assert(sizeof(cbind_done_arg) == OUTCALL_DONE_ARG_BYTES, "cbind_done_arg is 48 bytes");
_Static_assert(sizeof(content_bind_state) <= EV_MAX_STATE_BYTES, "content_bind_state fits EV_MAX_STATE_BYTES");
_Static_assert(sizeof(cbind_text_parsed) <= CBIND_PARSE_HEAD_BYTES, "cbind_text_parsed fits the parse head room");

__attribute__((warn_unused_result)) uint8_t cbind_field_code_of(core_str_t name);
__attribute__((warn_unused_result)) uint8_t cbind_media_slot_of(core_str_t name);
__attribute__((warn_unused_result)) bool cbind_check_text(core_str_t text, uint32_t *out_key_events, uint32_t *out_untypeable);
__attribute__((warn_unused_result)) bool cbind_parse_text_blob(core_str_t text, unsigned char *scratch, size_t scratch_cap, cbind_text_parsed *out_parsed);
__attribute__((warn_unused_result)) bool cbind_blob_key_at(const cbind_key_query *query, uint16_t *out_key_code, uint8_t *out_pressed);
__attribute__((warn_unused_result)) const char *cbind_fail_reason_text(uint8_t fail_code);
__attribute__((warn_unused_result)) bool cbind_media_dir_ok(core_str_t path);
__attribute__((warn_unused_result)) bool cbind_parse_reply(core_str_t body, unsigned char *work, size_t work_bytes, cbind_reply_parsed *out_reply);
__attribute__((warn_unused_result)) bool cbind_decode_json_string(core_str_t quoted, unsigned char *work, size_t work_bytes, core_str_t *out_text);
__attribute__((warn_unused_result)) uint8_t cbind_refusal_fail_code(core_str_t code);

__attribute__((warn_unused_result)) bool cbind_stored_text_envelope(const content_bind_state *state, const uint8_t target_hash[WORK_CONTENT_HASH_BYTES],
                                                                    uint8_t out_hash[WORK_CONTENT_HASH_BYTES]);
__attribute__((warn_unused_result)) bool cbind_stored_image_envelope(const content_bind_state *state, uint8_t slot,
                                                                     const uint8_t target_hash[WORK_CONTENT_HASH_BYTES],
                                                                     uint8_t out_hash[WORK_CONTENT_HASH_BYTES]);

__attribute__((warn_unused_result)) uint8_t cbind_phase(const content_bind_state *state);
__attribute__((warn_unused_result)) bool cbind_has_job(const content_bind_state *state);
__attribute__((warn_unused_result)) uint8_t cbind_fetch_slot(const content_bind_state *state);

extern const ev_module content_bind_module;

#endif
