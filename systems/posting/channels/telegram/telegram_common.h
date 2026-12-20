#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_TELEGRAM_COMMON_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_TELEGRAM_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum {
    TELEGRAM_SERVICE = CHANNELS_SERVICE_BOT,
    TELEGRAM_TEXT_MAX_CHARS = 4096,
    TELEGRAM_CAPTION_MAX_CHARS = 1024,
    TELEGRAM_TEXT_BUF_MAX = 8192,
    TELEGRAM_URL_MAX = 512,
    TELEGRAM_CHAT_ID_MAX = 32,
    TELEGRAM_DESC_MAX = 128,
    TELEGRAM_SCRATCH_BYTES = 57344,
    TELEGRAM_GO_SLOTS = 4
};

enum {
    TELEGRAM_REFUSE_NONE = 0,
    TELEGRAM_REFUSE_NOT_SUPPORTED = 1,
    TELEGRAM_REFUSE_BAD_SERVICE = 2,
    TELEGRAM_REFUSE_NO_CONTENT = 3,
    TELEGRAM_REFUSE_BAD_CHAT_ID = 4,
    TELEGRAM_REFUSE_BAD_MESSAGE_ID = 5,
    TELEGRAM_REFUSE_TEXT_EMPTY = 6,
    TELEGRAM_REFUSE_TEXT_TOO_LONG = 7,
    TELEGRAM_REFUSE_CAPTION_TOO_LONG = 8,
    TELEGRAM_REFUSE_BAD_PHOTO_URL = 9,
    TELEGRAM_REFUSE_BAD_UTF8 = 10,
    TELEGRAM_REFUSE_BODY_TOO_LONG = 11,
    TELEGRAM_REFUSE_NO_SCRATCH = 12,
    TELEGRAM_REFUSE_CONTENT_MISMATCH = 13,
    TELEGRAM_REFUSE_BAD_STEP = 14
};

typedef struct telegram_content {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t revision;
    uint32_t text_bytes;
    uint16_t photo_url_bytes;
    uint8_t channel;
    uint8_t has_photo;
    uint8_t chat_id_bytes;
    uint8_t reserved[3];
    char chat_id[TELEGRAM_CHAT_ID_MAX];
    char photo_url[TELEGRAM_URL_MAX];
    char text[TELEGRAM_TEXT_BUF_MAX];
} telegram_content;

typedef struct telegram_ref {
    uint8_t bytes;
    char value[CHANNELS_CALL_REF_MAX];
} telegram_ref;

typedef struct telegram_go_slot {
    uint64_t go_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t used;
    uint8_t answered;
    uint8_t ref_bytes;
    char ref[CHANNELS_CALL_REF_MAX];
} telegram_go_slot;

typedef struct telegram_go_table {
    telegram_go_slot slots[TELEGRAM_GO_SLOTS];
    uint32_t next_slot;
    uint32_t reserved;
} telegram_go_table;

typedef struct telegram_state {
    telegram_content content;
    telegram_go_table gos;
} telegram_state;

typedef struct telegram_scratch {
    _Alignas(16) unsigned char bytes[TELEGRAM_SCRATCH_BYTES];
} telegram_scratch;

typedef struct telegram_parsed {
    outcall_result result;
    uint8_t desc_bytes;
    uint8_t has_ok_true;
    uint8_t has_message_id;
    uint8_t not_modified;
    uint8_t has_delete_true;
    uint8_t reserved[3];
    uint64_t message_id;
    char description[TELEGRAM_DESC_MAX];
} telegram_parsed;

_Static_assert(sizeof(telegram_ref) == 32, "telegram_ref is 32 bytes");
_Static_assert(sizeof(telegram_go_slot) == 48, "telegram_go_slot is 48 bytes");
_Static_assert(sizeof(telegram_go_table) == 200, "telegram_go_table is 200 bytes");
_Static_assert(sizeof(telegram_content) == 8768, "telegram_content is 8768 bytes");
_Static_assert(sizeof(telegram_state) == 8968, "telegram_state is 8968 bytes");

#endif
