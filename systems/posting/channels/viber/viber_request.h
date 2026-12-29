#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_REQUEST_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/viber/viber_types.h"

enum {
    VIBER_REQUEST_SCRATCH_BYTES = 40960
};

typedef struct viber_request_scratch {
    _Alignas(16) unsigned char bytes[VIBER_REQUEST_SCRATCH_BYTES];
} viber_request_scratch;

extern const ev_module viber_module;

void viber_request_default_limits(viber_limits *out_limits);
void viber_request_limits_of(const editorial_channel_desc *desc, viber_limits *out_limits);
__attribute__((warn_unused_result)) bool viber_request_count_chars(core_str_t text, uint32_t *out_chars);
__attribute__((warn_unused_result)) bool viber_request_escape_json(core_buf_t *out_buf, core_str_t text);
__attribute__((warn_unused_result)) bool viber_request_valid_member(core_str_t member);
__attribute__((warn_unused_result)) bool viber_request_valid_media_url(core_str_t url, uint32_t max_bytes);
__attribute__((warn_unused_result)) bool viber_request_valid_picture_url(core_str_t url, uint32_t max_bytes);
__attribute__((warn_unused_result)) viber_image_reason viber_request_check_image(const posting_content_view *content,
                                                                                 const editorial_channel_desc *desc);
__attribute__((warn_unused_result)) uint32_t viber_request_image_refusal(viber_image_reason reason);

#endif
