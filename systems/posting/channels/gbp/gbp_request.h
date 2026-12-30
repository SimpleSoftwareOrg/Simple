#ifndef SYSTEMS_POSTING_CHANNELS_GBP_GBP_REQUEST_H
#define SYSTEMS_POSTING_CHANNELS_GBP_GBP_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/gbp_common/gbp_common.h"

enum {
    GBP_REQUEST_SCRATCH_BYTES = 34816,
    GBP_REQUEST_TAIL_ROOM = 13312
};

typedef enum gbp_req_reason {
    GBP_REQ_OK = 0,
    GBP_REQ_BAD_ARG = 1,
    GBP_REQ_BAD_SERVICE = 2,
    GBP_REQ_UNSUPPORTED_OP = 3,
    GBP_REQ_NO_LOCAL_TIME = 4,
    GBP_REQ_BAD_TIME = 5,
    GBP_REQ_TEXT_LIMIT = 6,
    GBP_REQ_TITLE_LIMIT = 7,
    GBP_REQ_MEDIA_LIMIT = 8,
    GBP_REQ_BAD_URL = 9,
    GBP_REQ_INVALID_UTF8 = 10,
    GBP_REQ_BAD_LANG = 11,
    GBP_REQ_BAD_NAME = 12,
    GBP_REQ_TOO_LARGE = 13
} gbp_req_reason;

typedef struct gbp_post_input {
    core_str_t lang;
    core_str_t summary;
    core_str_t title;
    core_str_t media_url;
    core_str_t cta_url;
    core_str_t remote_name;
    core_str_t post_id_ref;
    int64_t start_utc;
    int64_t end_utc;
    int32_t start_offset_s;
    int32_t end_offset_s;
    uint8_t media_count;
    uint8_t has_local_time;
    uint8_t reserved[6];
} gbp_post_input;

typedef struct gbp_request_scratch {
    _Alignas(16) unsigned char bytes[GBP_REQUEST_SCRATCH_BYTES];
} gbp_request_scratch;

typedef struct gbp_request_call {
    outcall_go outgoing;
    uint64_t go_seq;
} gbp_request_call;

typedef struct gbp_request_built {
    outcall_request fixed;
    uint32_t tail_len;
    unsigned char tail[GBP_REQUEST_TAIL_ROOM];
} gbp_request_built;

__attribute__((warn_unused_result)) gbp_req_reason gbp_request_check_post(const gbp_post_input *input, bool needs_name);
__attribute__((warn_unused_result)) uint32_t gbp_refuse_code(gbp_req_reason reason);

__attribute__((warn_unused_result)) gbp_req_reason gbp_request_build_send(const gbp_request_call *call, const gbp_post_input *input,
                                                                          gbp_request_scratch *scratch, gbp_request_built *built);
__attribute__((warn_unused_result)) gbp_req_reason gbp_request_build_edit(const gbp_request_call *call, const gbp_post_input *input,
                                                                          gbp_request_scratch *scratch, gbp_request_built *built);
__attribute__((warn_unused_result)) gbp_req_reason gbp_request_build_delete(const gbp_request_call *call, core_str_t remote_name,
                                                                            gbp_request_scratch *scratch, gbp_request_built *built);
__attribute__((warn_unused_result)) gbp_req_reason gbp_request_build_check(const gbp_request_call *call, gbp_request_scratch *scratch,
                                                                           gbp_request_built *built);
__attribute__((warn_unused_result)) gbp_req_reason gbp_request_build_refresh(const gbp_request_call *call, gbp_request_scratch *scratch,
                                                                             gbp_request_built *built);

#endif
