#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_SRC_TELEGRAM_PARSE_PART_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_SRC_TELEGRAM_PARSE_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/channels/telegram/telegram_parse.h"

enum {
    TG_KEY_NONE = 0,
    TG_KEY_OK = 1,
    TG_KEY_RESULT = 2,
    TG_KEY_ERROR_CODE = 3,
    TG_KEY_DESCRIPTION = 4,
    TG_KEY_PARAMETERS = 5,
    TG_KEY_MESSAGE_ID = 6,
    TG_KEY_CHAT = 7,
    TG_KEY_CHAT_ID = 8,
    TG_KEY_RETRY_AFTER = 9,
    TG_KEY_USERNAME = 10
};

enum {
    TG_CTX_ROOT = 1,
    TG_CTX_RESULT = 2,
    TG_CTX_PARAMS = 3,
    TG_CTX_CHAT = 4,
    TG_CTX_SKIP = 5
};

enum { TG_OK_UNSAID = 0, TG_OK_TRUE = 1, TG_OK_FALSE = 2 };

enum {
    TG_RES_ABSENT = 0,
    TG_RES_OBJ = 1,
    TG_RES_TRUE = 2,
    TG_RES_OTHER = 3
};

enum {
    TG_SAID_OTHER = 0,
    TG_SAID_NO_RIGHTS = 1,
    TG_SAID_MESSAGE_GONE = 2
};

typedef struct telegram_json_doc {
    uint64_t message_id;
    int64_t chat_id;
    uint32_t error_code;
    uint32_t retry_after_s;
    uint8_t ok_state;
    uint8_t result_kind;
    uint8_t has_message_id;
    uint8_t has_chat_id;
    uint8_t has_error_code;
    uint8_t has_retry_after;
    uint8_t has_desc;
    uint8_t has_params;
    uint8_t not_modified;
    uint8_t malformed;
    uint8_t desc_bytes;
    uint8_t said;
    uint8_t has_username;
    uint8_t user_bytes;
    char username[TELEGRAM_CHAT_ID_MAX];
    char description[TELEGRAM_DESC_MAX];
} telegram_json_doc;

__attribute__((warn_unused_result)) bool telegram_parse_i64(core_str_t text, int64_t *value);
__attribute__((warn_unused_result)) bool telegram_parse_names_the_message(const telegram_parse_input *input, const telegram_json_doc *doc);
__attribute__((warn_unused_result)) bool telegram_parse_json(const telegram_parse_input *input, telegram_json_doc *doc);
void telegram_parse_format_remote(const telegram_json_doc *doc, char out[CHANNELS_DONE_REMOTE_ID_MAX],
                                  uint8_t *out_len);

#endif
