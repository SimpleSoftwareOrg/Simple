#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_TELEGRAM_REQUEST_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_TELEGRAM_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/telegram/telegram_common.h"

enum {
    TELEGRAM_REQ_PATH_BYTES = 128,
    TELEGRAM_REQ_JSON_BYTES = 16384,
    TELEGRAM_REQ_BODY_BYTES = 16448,
    TELEGRAM_REQ_TAIL_BYTES = 16640,
    TELEGRAM_REQ_ARENA_BYTES = TELEGRAM_REQ_JSON_BYTES + TELEGRAM_REQ_PATH_BYTES + TELEGRAM_REQ_BODY_BYTES
};

typedef struct telegram_req_call {
    const ev_head *head;
    const outcall_go *event;
} telegram_req_call;

typedef struct telegram_req_work {
    unsigned char *json_room;
    unsigned char *path_room;
    unsigned char *body_room;
    uint32_t json_bytes;
    uint32_t path_bytes;
    uint32_t body_bytes;
    uint16_t operation;
    uint8_t has_photo;
    uint8_t method_code;
} telegram_req_work;

typedef struct telegram_req_out {
    outcall_request fixed;
    unsigned char *tail;
    uint32_t tail_cap;
    uint32_t tail_bytes;
} telegram_req_out;

void telegram_req_work_bind(telegram_req_work *work, unsigned char *arena, size_t arena_bytes);
__attribute__((warn_unused_result)) bool telegram_request_count_utf16(core_str_t text, size_t *units);
__attribute__((warn_unused_result)) bool telegram_request_chat_id_valid(core_str_t chat_id);
__attribute__((warn_unused_result)) bool telegram_request_photo_url_valid(core_str_t url);
__attribute__((warn_unused_result)) bool telegram_request_message_id_text(core_str_t raw, core_str_t chat_id, uint64_t *message_id);
__attribute__((warn_unused_result)) bool telegram_request_message_id_of(const channels_call_arg *arg, core_str_t chat_id, uint64_t *message_id);
__attribute__((warn_unused_result)) uint32_t telegram_request_build(const posting_content_view *content, const telegram_req_call *call,
                                                                    telegram_req_work *work, telegram_req_out *built);

#endif
