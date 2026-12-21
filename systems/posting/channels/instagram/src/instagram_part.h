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
    INSTAGRAM_REQ_FORM_CAP = 16512,
    INSTAGRAM_PARSE_TOK_CAP = 9000,
    INSTAGRAM_GRAPH_CODE_PERM_FIRST = 200,
    INSTAGRAM_GRAPH_CODE_PERM_LAST = 299,
    INSTAGRAM_GRAPH_CODE_RATE_4 = 4,
    INSTAGRAM_GRAPH_CODE_RATE_17 = 17,
    INSTAGRAM_GRAPH_CODE_RATE_32 = 32,
    INSTAGRAM_GRAPH_CODE_RATE_613 = 613,
    INSTAGRAM_GRAPH_CODE_RATE_9 = 9,
    INSTAGRAM_GRAPH_SUBCODE_DAY_LIMIT = 2207042,
    INSTAGRAM_GRAPH_CODE_AUTH = 190,
    INSTAGRAM_GRAPH_CODE_PERM_10 = 10,
    INSTAGRAM_GRAPH_CODE_CONTENT_100 = 100,
    INSTAGRAM_GRAPH_CODE_CONTENT_36003 = 36003,
    INSTAGRAM_GRAPH_CODE_NOT_READY = 9007,
    INSTAGRAM_GRAPH_SUBCODE_NOT_READY = 2207027,
    INSTAGRAM_GRAPH_CODE_TEMP_1 = 1,
    INSTAGRAM_GRAPH_CODE_TEMP_2 = 2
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

typedef struct instagram_graph_error {
    uint32_t code;
    uint32_t subcode;
    bool has_error;
    bool valid_object;
    bool has_code;
    bool has_subcode;
    bool malformed;
    uint8_t msg_bytes;
    uint8_t reserved[2];
    char message[CHANNELS_REFUSAL_TEXT_MAX];
} instagram_graph_error;

typedef struct instagram_list_verdict {
    uint8_t verdict;
    uint8_t remote_bytes;
    uint16_t permalink_bytes;
    bool malformed;
    uint8_t reserved[3];
    char remote_id[INSTAGRAM_MEDIA_ID_MAX];
    char permalink[INSTAGRAM_PERMALINK_MAX];
} instagram_list_verdict;

typedef struct instagram_list_item {
    int64_t utc;
    uint16_t permalink_bytes;
    uint8_t id_bytes;
    uint8_t has_id;
    uint8_t has_caption;
    uint8_t has_time;
    uint8_t caption_match;
    uint8_t bad_field;
    char remote_id[INSTAGRAM_MEDIA_ID_MAX];
    char permalink[INSTAGRAM_PERMALINK_MAX];
} instagram_list_item;

typedef struct instagram_list_walk {
    const instagram_check_target *target;
    instagram_list_verdict *dest;
    instagram_list_item item;
    uint32_t depth;
    uint8_t in_data;
    uint8_t in_item;
    uint8_t seen_data;
    uint8_t has_error;
    uint8_t had_unsure;
    uint8_t found;
    uint8_t expect;
    uint8_t reserved;
} instagram_list_walk;

typedef struct instagram_parse_work {
    unsigned char tok_room[INSTAGRAM_PARSE_TOK_CAP];
    instagram_list_walk list_walk;
    instagram_list_verdict list_verdict;
    instagram_parse_outcome outcome;
    posting_content_view view_room;
} instagram_parse_work;

typedef struct instagram_status_verdict {
    instagram_container_state state;
    uint8_t id_bytes;
    bool has_error;
    bool malformed;
    uint8_t reserved;
    char remote_id[INSTAGRAM_MEDIA_ID_MAX];
} instagram_status_verdict;

_Static_assert(sizeof(instagram_request_work) <= sizeof(instagram_request_scratch), "request work fits scratch");
_Static_assert(sizeof(instagram_parse_work) <= sizeof(instagram_parse_scratch), "parse work fits scratch");

uint8_t instagram_to_u8(size_t val);
uint16_t instagram_to_u16(size_t val);
uint32_t instagram_to_u32(size_t val);
bool instagram_https_url_valid(core_str_t url);

bool instagram_req_plan_valid(const posting_content_view *content, const instagram_carousel_table *carousel,
                              const outcall_go *event, instagram_refuse_reason *reason);
bool instagram_req_build_into(instagram_request_work *work, const posting_content_view *content,
                              const outcall_go *event, instagram_refuse_reason *reason);
uint32_t instagram_req_tail_bytes(const instagram_request_work *work, uint16_t operation);
void instagram_req_fixed_of(const instagram_request_work *work, const ev_head *head, const outcall_go *event,
                            outcall_request *fixed);
void instagram_req_tail_of(const instagram_request_work *work, uint16_t operation, unsigned char *tail);

bool instagram_parse_graph_error(core_str_t body, instagram_parse_work *work, instagram_graph_error *dest);
void instagram_classify_graph_error(const instagram_call_record *record, const instagram_graph_error *err,
                                    uint16_t http_status, instagram_parse_outcome *outcome);

void instagram_parse_list_body(core_str_t body, const instagram_check_target *target,
                               instagram_parse_work *work, instagram_list_verdict *dest);
bool instagram_parse_status_body(core_str_t body, instagram_parse_work *work, instagram_status_verdict *dest);
bool instagram_parse_id_body(core_str_t body, size_t max_bytes, instagram_parse_work *work,
                             instagram_status_verdict *dest);
bool instagram_call_is_quota(const instagram_call_record *record);
bool instagram_call_is_carousel_container(const instagram_call_record *record);
bool instagram_call_is_carousel_item(const instagram_call_record *record);
bool instagram_carousel_index(const instagram_call_record *record, uint8_t *index_out);

#endif
