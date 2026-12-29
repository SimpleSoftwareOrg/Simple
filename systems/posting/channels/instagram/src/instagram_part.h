#ifndef SYSTEMS_POSTING_CHANNELS_INSTAGRAM_SRC_INSTAGRAM_PART_H
#define SYSTEMS_POSTING_CHANNELS_INSTAGRAM_SRC_INSTAGRAM_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/instagram/instagram.h"

enum {
    INSTAGRAM_REQ_PATH_CAP = 512,
    INSTAGRAM_REQ_AUTH_CAP = 128,
    INSTAGRAM_REQ_BODY_CAP = 17408,
    INSTAGRAM_REQ_FORM_CAP = 16512
};

typedef struct instagram_request_work {
    core_buf_t form;
    core_buf_t path;
    core_buf_t auth;
    core_buf_t body;
    cred_writer writer;
    posting_content_view view_room;
    const instagram_carousel_table *carousel;
    char user_id_room[POSTING_CONTENT_ROUTE_ID_BYTES];
    uint8_t user_id_bytes;
    uint8_t reserved[7];
    char children_room[INSTAGRAM_CAROUSEL_MAX * (INSTAGRAM_CONTAINER_ID_MAX + 1)];
    char form_room[INSTAGRAM_REQ_FORM_CAP];
    char path_room[INSTAGRAM_REQ_PATH_CAP];
    char auth_room[INSTAGRAM_REQ_AUTH_CAP];
    char body_room[INSTAGRAM_REQ_BODY_CAP];
} instagram_request_work;

_Static_assert(sizeof(instagram_request_work) <= sizeof(instagram_request_scratch), "request work fits scratch");

__attribute__((warn_unused_result)) bool instagram_https_url_valid(core_str_t url);

__attribute__((warn_unused_result)) bool instagram_req_plan_valid(const posting_content_view *content, const instagram_carousel_table *carousel,
                                                                  const outcall_go *event, instagram_refuse_reason *reason);
__attribute__((warn_unused_result)) bool instagram_req_build_into(instagram_request_work *work, const posting_content_view *content,
                                                                  const outcall_go *event, instagram_refuse_reason *reason);
__attribute__((warn_unused_result)) uint32_t instagram_req_tail_bytes(const instagram_request_work *work, uint16_t operation);
void instagram_req_fixed_of(const instagram_request_work *work, const ev_head *head, const outcall_go *event,
                            outcall_request *fixed);
void instagram_req_tail_of(const instagram_request_work *work, uint16_t operation, unsigned char *tail);

__attribute__((warn_unused_result)) bool instagram_call_is_carousel_container(const instagram_call_record *record);
__attribute__((warn_unused_result)) bool instagram_call_is_carousel_item(const instagram_call_record *record);
__attribute__((warn_unused_result)) bool instagram_carousel_index(const instagram_call_record *record, uint8_t *index_out);

#endif
