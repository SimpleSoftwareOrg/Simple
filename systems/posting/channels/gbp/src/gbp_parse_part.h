#ifndef SYSTEMS_POSTING_CHANNELS_GBP_SRC_GBP_PARSE_PART_H
#define SYSTEMS_POSTING_CHANNELS_GBP_SRC_GBP_PARSE_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/posting/channels/gbp/gbp_parse.h"

enum {
    GBP_JSON_SCRATCH_BYTES = 1024,
    GBP_KEY_BUF_BYTES = 32,
    GBP_TIME_BUF_BYTES = 64,
    GBP_TITLE_BUF_BYTES = 256,
    GBP_STATUS_BUF_BYTES = 40,
    GBP_JSON_DEPTH_MAX = 16,
    GBP_U32_DIGITS_MAX = 10
};

typedef struct gbp_post_start {
    uint32_t year;
    uint32_t month;
    uint32_t day;
    uint32_t hours;
    uint32_t minutes;
} gbp_post_start;

typedef struct gbp_text_slot {
    char *room;
    size_t cap;
    uint32_t *length;
    uint8_t *seen;
} gbp_text_slot;

typedef struct gbp_post_fields {
    uint32_t name_bytes;
    uint32_t url_bytes;
    uint32_t create_bytes;
    uint32_t title_bytes;
    uint8_t post_state;
    uint8_t bad_shape;
    uint8_t seen_name;
    uint8_t seen_state;
    uint8_t seen_url;
    uint8_t seen_create;
    uint8_t seen_title;
    uint8_t seen_event;
    uint8_t seen_date;
    uint8_t create_valid;
    gbp_post_start start;
    int64_t create_utc;
    char name[GBP_REMOTE_NAME_MAX];
    char search_url[GBP_SEARCH_URL_MAX];
    char create_text[GBP_TIME_BUF_BYTES];
    char title[GBP_TITLE_BUF_BYTES];
} gbp_post_fields;

typedef struct gbp_error_fields {
    uint32_t code;
    uint32_t status_bytes;
    uint32_t message_bytes;
    uint8_t has_error;
    uint8_t bad_shape;
    uint8_t seen_code;
    uint8_t seen_status;
    uint8_t seen_message;
    uint8_t reserved[3];
    char status[GBP_STATUS_BUF_BYTES];
    char message[GBP_ERROR_MSG_MAX];
} gbp_error_fields;

typedef struct gbp_parse_work {
    jpull_t parser;
    gbp_post_fields post;
    gbp_post_fields matched;
    gbp_error_fields error;
    gbp_parsed detail;
    unsigned char json_room[GBP_JSON_SCRATCH_BYTES];
} gbp_parse_work;

_Static_assert(sizeof(gbp_parse_work) <= sizeof(gbp_parse_scratch), "work fits parse scratch");

__attribute__((warn_unused_result)) bool gbp_json_open(gbp_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool gbp_json_skip_value(jpull_t *parser, jpull_kind_t first);
__attribute__((warn_unused_result)) bool gbp_json_parse_post(gbp_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool gbp_json_parse_post_object(jpull_t *parser, gbp_post_fields *post);
__attribute__((warn_unused_result)) bool gbp_json_parse_empty_object(gbp_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool gbp_json_parse_error(gbp_parse_work *work, core_str_t body);
__attribute__((warn_unused_result)) bool gbp_json_expect_end(jpull_t *parser);
__attribute__((warn_unused_result)) bool gbp_json_copy_capped(core_str_t src, char *dst, size_t cap, uint32_t *out_len);
__attribute__((warn_unused_result)) bool gbp_json_read_text(jpull_t *parser, const gbp_text_slot *slot, gbp_post_fields *post);
__attribute__((warn_unused_result)) bool gbp_json_read_event(jpull_t *parser, gbp_post_fields *post);
__attribute__((warn_unused_result)) bool gbp_json_u32(core_str_t text, uint32_t *out);

__attribute__((warn_unused_result)) uint8_t gbp_state_verdict(const gbp_post_fields *post, const gbp_parse_input *input);
__attribute__((warn_unused_result)) uint8_t gbp_check_list(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched);

__attribute__((warn_unused_result)) bool gbp_pack_remote_id(core_str_t full_name, channels_done_arg *done);
void gbp_verdict_init_result(const gbp_parse_input *input, uint8_t outcome, uint8_t exchanged, gbp_parsed *parsed);
void gbp_verdict_named(const gbp_parse_input *input, uint8_t verdict, gbp_parsed *parsed);
void gbp_verdict_driver(const gbp_parse_input *input, gbp_parsed *parsed);
void gbp_verdict_refresh(const gbp_parse_input *input, gbp_parsed *parsed);
void gbp_verdict_http(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed);
void gbp_place_check(const gbp_parse_input *input, gbp_parsed *parsed);

#endif
