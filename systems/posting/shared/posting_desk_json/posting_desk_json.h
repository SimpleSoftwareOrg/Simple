#ifndef SYSTEMS_POSTING_SHARED_POSTING_DESK_JSON_POSTING_DESK_JSON_H
#define SYSTEMS_POSTING_SHARED_POSTING_DESK_JSON_POSTING_DESK_JSON_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/post/post.h"

enum {
    POSTING_DESK_JSON_TEXT_MAX = 8192,
    POSTING_DESK_JSON_TICKETS_MAX = 16,
    POSTING_DESK_JSON_NOTE_MAX = 256,
    POSTING_DESK_JSON_OK = 0,
    POSTING_DESK_JSON_BAD_ARG = 1,
    POSTING_DESK_JSON_UNTYPEABLE = 2,
    POSTING_DESK_JSON_TOO_LONG = 3
};

typedef struct posting_desk_json_ticket {
    core_str_t name;
    int64_t price;
    uint8_t per_couple;
    uint8_t reserved[7];
} posting_desk_json_ticket;

typedef struct posting_desk_json_fields {
    core_str_t title;
    core_str_t short_text;
    core_str_t body_text;
    core_str_t lineup;
    core_str_t dress_code;
    const posting_desk_json_ticket *tickets;
    uint8_t ticket_count;
    uint8_t has_start_local;
    uint8_t has_end_local;
    uint8_t reserved[5];
    post_local_date start_local;
    post_local_date end_local;
} posting_desk_json_fields;

typedef struct posting_desk_json_result {
    const char *first_field;
    uint32_t bytes;
    uint32_t untypeable_count;
    uint8_t status;
    uint8_t field_count;
    uint8_t reserved[6];
} posting_desk_json_result;

typedef struct posting_desk_json_writer {
    char *out;
    const char *current_field;
    const char *first_field;
    size_t cap;
    size_t used;
    uint32_t untypeable;
    uint8_t field_count;
    uint8_t overflow;
    uint8_t reserved[2];
} posting_desk_json_writer;

void posting_desk_json_begin(posting_desk_json_writer *writer, char *out, size_t cap);
void posting_desk_json_put_core(posting_desk_json_writer *writer, const posting_desk_json_fields *fields);
void posting_desk_json_open_tickets(posting_desk_json_writer *writer);
void posting_desk_json_put_ticket(posting_desk_json_writer *writer, uint8_t index,
                                  const posting_desk_json_ticket *row);
void posting_desk_json_close_tickets(posting_desk_json_writer *writer);
__attribute__((warn_unused_result)) posting_desk_json_result posting_desk_json_finish(posting_desk_json_writer *writer);
__attribute__((warn_unused_result)) posting_desk_json_result posting_desk_json_build(const posting_desk_json_fields *fields, char *out, size_t cap);
__attribute__((warn_unused_result)) size_t posting_desk_json_format_untypeable(uint32_t count, char *buf, size_t cap);
__attribute__((warn_unused_result)) size_t posting_desk_json_format_wait_note(const posting_desk_json_result *result, uint8_t image_count,
                                                                              char *buf, size_t cap);

#endif
