#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_REQUEST_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/facebook/facebook_common.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    FACEBOOK_REQ_METHOD_CAP = 16,
    FACEBOOK_REQ_HOST_CAP = 64,
    FACEBOOK_REQ_TYPE_CAP = 64,
    FACEBOOK_REQ_PATH_CAP = 2048,
    FACEBOOK_REQ_AUTH_CAP = 256,
    FACEBOOK_REQ_BODY_CAP = CRED_BODY_MAX + 64,
    FACEBOOK_REQ_TEXT_CAP = CRED_BODY_MAX
};

typedef enum facebook_build_reason {
    FACEBOOK_BUILD_OK = 0,
    FACEBOOK_BUILD_BAD_SERVICE = 1,
    FACEBOOK_BUILD_UNSUPPORTED_OP = 2,
    FACEBOOK_BUILD_BAD_PAGE_ID = 3,
    FACEBOOK_BUILD_BAD_POST_ID = 4,
    FACEBOOK_BUILD_EMPTY_TEXT = 5,
    FACEBOOK_BUILD_BAD_UTF8 = 6,
    FACEBOOK_BUILD_TEXT_TOO_LONG = 7,
    FACEBOOK_BUILD_BODY_TOO_LONG = 8,
    FACEBOOK_BUILD_BAD_URL = 9,
    FACEBOOK_BUILD_BAD_SCHEDULE = 10,
    FACEBOOK_BUILD_TEMPLATE_ERR = 11
} facebook_build_reason;

typedef struct facebook_request_input {
    uint64_t starts;
    uint64_t go_seq;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t budget_ms;
    uint32_t schedule_ahead_s;
    uint16_t service;
    uint16_t operation;
    bool is_photo;
    bool use_identity_template;
    uint8_t reserved[2];
    core_str_t page_id;
    core_str_t post_id;
    core_str_t message;
    core_str_t link;
    core_str_t image_url;
} facebook_request_input;

typedef struct facebook_request_work {
    cred_writer writer;
    core_buf_t path;
    core_buf_t auth;
    core_buf_t body;
    core_buf_t scratch;
    char path_room[FACEBOOK_REQ_PATH_CAP];
    char auth_room[FACEBOOK_REQ_AUTH_CAP];
    char body_room[FACEBOOK_REQ_BODY_CAP];
    char scratch_room[FACEBOOK_REQ_TEXT_CAP];
} facebook_request_work;

typedef struct facebook_request_result {
    bool built;
    uint8_t reserved[3];
    facebook_build_reason reason;
    outcall_request fixed;
    outcall_result refusal;
    core_str_t method;
    core_str_t host;
    core_str_t path_tpl;
    core_str_t content_type;
    core_str_t auth_tpl;
    core_str_t body_tpl;
} facebook_request_result;

__attribute__((warn_unused_result)) bool facebook_request_encode_form_value(core_buf_t *out, core_str_t value);
__attribute__((warn_unused_result)) facebook_build_reason facebook_request_check_text(core_str_t message, const editorial_channel_desc *desc, bool is_photo);
__attribute__((warn_unused_result)) const char *facebook_build_reason_text(facebook_build_reason reason);
__attribute__((warn_unused_result)) uint32_t facebook_refuse_code(facebook_build_reason reason);
__attribute__((warn_unused_result)) uint32_t facebook_request_tail_bytes(const facebook_request_result *built);
void facebook_request_write_tail(const facebook_request_result *built, unsigned char *tail);
__attribute__((warn_unused_result)) bool facebook_request_build(const facebook_request_input *input, const editorial_channel_desc *desc,
                                                                facebook_request_work *work, facebook_request_result *out);

#endif
