#ifndef SYSTEMS_POSTING_CHANNELS_GBP_SRC_GBP_REQUEST_PART_H
#define SYSTEMS_POSTING_CHANNELS_GBP_SRC_GBP_REQUEST_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/gbp/gbp_request.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    GBP_REQ_TEXT_ROOM = 12288,
    GBP_REQ_PATH_ROOM = 512,
    GBP_REQ_AUTH_ROOM = 128,
    GBP_REQ_CAPTURE_ROOM = 64,
    GBP_REQ_BODY_ROOM = 12288,
    GBP_LANG_MIN_BYTES = 2
};

typedef struct gbp_request_work {
    core_buf_t text;
    core_buf_t path;
    core_buf_t auth;
    core_buf_t capture;
    core_buf_t body;
    cred_writer writer;
    gbp_civil start_local;
    gbp_civil end_local;
    uint16_t operation;
    uint8_t account_len;
    uint8_t location_len;
    uint8_t has_cta;
    uint8_t reserved[3];
    posting_content_button button;
    char account_id[64];
    char location_id[64];
    char text_room[GBP_REQ_TEXT_ROOM];
    char path_room[GBP_REQ_PATH_ROOM];
    char auth_room[GBP_REQ_AUTH_ROOM];
    char capture_room[GBP_REQ_CAPTURE_ROOM];
    char body_room[GBP_REQ_BODY_ROOM];
} gbp_request_work;

_Static_assert(sizeof(gbp_request_work) <= sizeof(gbp_request_scratch), "work fits request scratch");

__attribute__((warn_unused_result)) gbp_req_reason gbp_req_add_button(posting_content_button *button, const posting_content_view *item, gbp_post_input *input);
__attribute__((warn_unused_result)) gbp_req_reason gbp_req_check_ended(const outcall_go *outgoing, const posting_content_view *item, int64_t now_us);

__attribute__((warn_unused_result)) bool gbp_req_safe_ref(core_str_t ref);
__attribute__((warn_unused_result)) gbp_req_reason gbp_req_check_go(const outcall_go *outgoing);
__attribute__((warn_unused_result)) gbp_req_reason gbp_req_check_times(const gbp_post_input *input, gbp_civil *start_local, gbp_civil *end_local);

__attribute__((warn_unused_result)) gbp_req_reason gbp_req_write_post_json(const gbp_post_input *input, const gbp_civil *start_local,
                                                                           const gbp_civil *end_local, core_buf_t *out);

__attribute__((warn_unused_result)) bool gbp_req_path_template(gbp_request_work *work, core_str_t remote_name, core_str_t post_ref);
__attribute__((warn_unused_result)) bool gbp_req_auth_template(gbp_request_work *work);
__attribute__((warn_unused_result)) bool gbp_req_capture_template(gbp_request_work *work);
__attribute__((warn_unused_result)) bool gbp_req_body_template(gbp_request_work *work, bool is_refresh);
__attribute__((warn_unused_result)) uint32_t gbp_req_tail_bytes(const gbp_request_work *work);
void gbp_req_fixed_of(const gbp_request_work *work, const outcall_go *outgoing, uint64_t go_seq,
                      outcall_request *fixed);
void gbp_req_tail_of(const gbp_request_work *work, unsigned char *tail);
__attribute__((warn_unused_result)) bool gbp_req_emit_built(gbp_request_work *work, const outcall_go *outgoing, uint64_t go_seq, gbp_request_built *built);

#endif
