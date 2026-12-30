#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_SRC_TELEGRAM_REQUEST_PART_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_SRC_TELEGRAM_REQUEST_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/channels/telegram/telegram_request.h"

enum {
    TELEGRAM_METHOD_SEND_MESSAGE = 1,
    TELEGRAM_METHOD_SEND_PHOTO = 2,
    TELEGRAM_METHOD_EDIT_TEXT = 3,
    TELEGRAM_METHOD_EDIT_CAPTION = 4,
    TELEGRAM_METHOD_DELETE_MESSAGE = 5
};

typedef struct telegram_req_plan {
    core_str_t chat_id;
    core_str_t text;
    core_str_t photo_url;
    uint64_t message_id;
    uint16_t operation;
    uint8_t method_code;
    uint8_t has_photo;
    uint8_t account;
    uint8_t reserved[3];
} telegram_req_plan;

__attribute__((warn_unused_result)) bool telegram_req_write_body(const telegram_req_plan *plan, telegram_req_work *work, uint32_t *refuse_reason);
__attribute__((warn_unused_result)) bool telegram_req_write_wire(const telegram_req_plan *plan, telegram_req_work *work);
__attribute__((warn_unused_result)) bool telegram_req_pack_out(const telegram_req_work *work, const telegram_req_call *call, telegram_req_out *built);

#endif
