#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_REQUEST_PART_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_REQUEST_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/viber/viber_request.h"

enum {
    VIBER_PATH_TPL_MAX = 64,
    VIBER_HEADER_TPL_MAX = 64,
    VIBER_BODY_RAW_MAX = CRED_BODY_MAX + 1,
    VIBER_BODY_TPL_MAX = CRED_BODY_MAX + 16
};

typedef struct viber_request_plan {
    core_str_t member;
    core_str_t text;
    core_str_t media;
    bool has_media;
    uint8_t reserved[7];
} viber_request_plan;

typedef struct viber_request_work {
    cred_writer writer;
    core_buf_t raw_buf;
    core_buf_t path_buf;
    core_buf_t header_value_buf;
    core_buf_t body_buf;
    char raw_room[VIBER_BODY_RAW_MAX];
    char path_room[VIBER_PATH_TPL_MAX];
    char header_value_room[VIBER_HEADER_TPL_MAX];
    char body_room[VIBER_BODY_TPL_MAX];
    char member_room[VIBER_MEMBER_ID_MAX];
    posting_content_view view_room;
    viber_limits limits;
    viber_request_plan plan;
} viber_request_work;

_Static_assert(sizeof(viber_request_work) <= VIBER_REQUEST_SCRATCH_BYTES, "viber_request_work fits scratch");

__attribute__((warn_unused_result)) uint32_t viber_request_check_go(const posting_content_view *content, const outcall_go *event,
                                                                    viber_request_work *work);
__attribute__((warn_unused_result)) bool viber_request_build_templates(viber_request_work *work);
__attribute__((warn_unused_result)) uint32_t viber_request_tail_bytes(const viber_request_work *work);
void viber_request_fill_fixed(const viber_request_work *work, const ev_head *head, const outcall_go *event,
                              outcall_request_headers *out_fixed);
void viber_request_write_tail(const viber_request_work *work, unsigned char *tail);

#endif
