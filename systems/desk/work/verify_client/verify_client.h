#ifndef SYSTEMS_DESK_WORK_VERIFY_CLIENT_VERIFY_CLIENT_H
#define SYSTEMS_DESK_WORK_VERIFY_CLIENT_VERIFY_CLIENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    VERIFY_CLIENT_SERVICE = 3,
    VERIFY_CLIENT_OPERATION = 1,
    VERIFY_CLIENT_QUEUE = 8,
    VERIFY_CLIENT_BUDGET_MS = 5000,
    VERIFY_CLIENT_FRAME_MAX = 1048576,
    VERIFY_CLIENT_FIELD_MAX = 8192,
    VERIFY_CLIENT_ANSWER_BODY_MAX = 65536,
    VERIFY_CLIENT_QUESTION_MAX = 4096,
    VERIFY_CLIENT_BUILD_SCRATCH = 8192,
    VERIFY_CLIENT_TAIL_MAX = 8192,
    VERIFY_CLIENT_SCRATCH_BYTES = 20736,
    VERIFY_CLIENT_TIMEOUT_DEFAULT = 5,
    VERIFY_CLIENT_TIMEOUT_MIN = 1,
    VERIFY_CLIENT_TIMEOUT_MAX = 60
};

typedef struct verify_client_arg {
    uint32_t frame_bytes;
    uint32_t field_bytes;
    uint8_t reserved[48];
} verify_client_arg;

typedef struct verify_client_blob_ref {
    uint8_t hash[WORK_HASH_BYTES];
    uint32_t bytes;
    uint32_t reserved;
} verify_client_blob_ref;

typedef struct verify_client_question {
    uint8_t question_code;
    uint8_t question_kind;
    uint8_t field_code;
    uint8_t reserved;
    core_str_t prefix;
    core_str_t suffix;
} verify_client_question;

typedef struct verify_client_build_input {
    uint64_t starts;
    uint64_t go_seq;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t budget_ms;
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    const verify_client_question *question;
    const verify_client_blob_ref *frame;
    const verify_client_blob_ref *field;
    core_str_t secret_name;
} verify_client_build_input;

typedef struct verify_client_build_output {
    outcall_request_blobs fixed;
    unsigned char *tail;
    uint32_t tail_cap;
    uint32_t tail_bytes;
    uint32_t reserved;
} verify_client_build_output;

typedef struct verify_client_parse_input {
    core_str_t body;
    unsigned char *scratch;
    uint32_t scratch_bytes;
    uint16_t http_status;
    uint16_t reserved;
} verify_client_parse_input;

typedef struct verify_client_parse_output {
    core_str_t reply;
    uint32_t tokens_in;
    uint32_t tokens_out;
    uint8_t refused;
    uint8_t reserved[3];
} verify_client_parse_output;

typedef struct verify_client_codec {
    bool (*build_request)(const verify_client_build_input *input,
                          unsigned char *scratch, uint32_t scratch_bytes,
                          verify_client_build_output *out);
    bool (*parse_answer)(const verify_client_parse_input *input,
                         verify_client_parse_output *out);
} verify_client_codec;

typedef struct verify_client_item {
    uint8_t frame_hash[WORK_HASH_BYTES];
    uint8_t field_hash[WORK_HASH_BYTES];
    uint64_t go_seq;
    uint32_t frame_bytes;
    uint32_t field_bytes;
    uint32_t run_id;
    uint32_t call;
    uint32_t wait_ticks;
    uint16_t step_index;
    uint8_t question_code;
    uint8_t question_kind;
    uint8_t field_code;
    uint8_t wait_fresh;
    uint8_t expired;
    uint8_t used;
    uint8_t answered;
    uint8_t reserved[3];
} verify_client_item;

typedef struct verify_client_state {
    const verify_client_codec *codec;
    verify_client_item items[VERIFY_CLIENT_QUEUE];
    uint32_t next_call;
    uint32_t timeout_ticks;
    uint32_t reserved_tick;
    uint8_t timeout_set;
    uint8_t reserved[3];
} verify_client_state;

_Static_assert(sizeof(verify_client_arg) == OUTCALL_ARG_BYTES, "verify_client_arg is 56 bytes");
_Static_assert(sizeof(verify_client_item) == 104, "verify_client_item is 104 bytes");
_Static_assert(sizeof(verify_client_state) == 856, "verify_client_state is 856 bytes");
_Static_assert(sizeof(verify_client_state) <= EV_MAX_STATE_BYTES, "verify_client_state fits EV_MAX_STATE_BYTES");

const verify_client_state *verify_client_read_state(const ev_view *view);
extern const ev_module verify_client_module;

#endif
