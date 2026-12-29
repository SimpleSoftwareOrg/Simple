#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_SRC_FACEBOOK_PARSE_PRIV_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_SRC_FACEBOOK_PARSE_PRIV_H

#include "systems/posting/channels/facebook/facebook_parse.h"

typedef struct facebook_error_info {
    bool valid;
    bool has_code;
    bool has_message;
    bool has_subcode;
    uint32_t code;
    uint32_t subcode;
    uint16_t msg_bytes;
    uint8_t msg_pad[2];
    char msg[FACEBOOK_ERROR_MSG_MAX_BYTES];
} facebook_error_info;

__attribute__((warn_unused_result)) bool facebook_pull_open(facebook_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool facebook_pull_skip_value(jpull_t *pull, jpull_tok_t *first);
__attribute__((warn_unused_result)) bool facebook_pull_read_u32(core_str_t text, uint32_t *out);
void facebook_sanitize_msg(core_str_t src, char dst[FACEBOOK_ERROR_MSG_MAX_BYTES], uint16_t *out_len);
__attribute__((warn_unused_result)) bool facebook_decode_prefix(core_str_t body, uint64_t quote_offset, uint8_t out[FACEBOOK_CHECK_PREFIX_BYTES],
                                                                uint8_t *out_len);
__attribute__((warn_unused_result)) bool facebook_parse_error_body(facebook_parse_work *work, core_str_t body, facebook_error_info *info);
__attribute__((warn_unused_result)) bool facebook_parse_send_ok(facebook_parse_work *work, core_str_t body, bool is_photo, channels_done_arg *done);
__attribute__((warn_unused_result)) bool facebook_parse_bool_success(facebook_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool facebook_parse_check_ok(facebook_parse_work *work, const facebook_parse_input *input, channels_done_arg *done);

#endif
