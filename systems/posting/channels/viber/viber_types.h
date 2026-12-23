#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_TYPES_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_TYPES_H

#include <stdint.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    VIBER_SERVICE = CHANNELS_SERVICE_BROADCAST,
    VIBER_CHANNEL_SLOT = CHANNELS_SLOT_BROADCAST,
    VIBER_TEXT_MAX_DEFAULT = 7000,
    VIBER_TEXT_MAX_DESC = 768,
    VIBER_CAPTION_MAX_DESC = 768,
    VIBER_MEDIA_URL_MAX = 2000,
    VIBER_IMAGE_MAX_COUNT = 1,
    VIBER_IMAGE_MAX_BYTES = 1048576,
    VIBER_MEMBER_ID_MAX = 64,
    VIBER_TOKEN_DIGITS_MAX = 19,
    VIBER_STATUS_MSG_MAX = 128,
    VIBER_RATE_LIMIT_WAIT_S = 360,
    VIBER_GO_SLOTS = 4,
    VIBER_HTTP_OK = 200,
    VIBER_HTTP_UNAUTHORIZED = 401,
    VIBER_HTTP_FORBIDDEN = 403,
    VIBER_HTTP_TOO_MANY = 429,
    VIBER_HTTP_SERVER_MIN = 500,
    VIBER_HTTP_SERVER_MAX = 599
};

enum {
    VIBER_STATUS_OK = 0,
    VIBER_STATUS_INVALID_URL = 1,
    VIBER_STATUS_INVALID_TOKEN = 2,
    VIBER_STATUS_BAD_DATA = 3,
    VIBER_STATUS_MISSING_DATA = 4,
    VIBER_STATUS_UNKNOWN_RECEIVER = 5,
    VIBER_STATUS_NOT_SUBSCRIBED = 6,
    VIBER_STATUS_BLOCKED = 7,
    VIBER_STATUS_NO_ACCOUNT = 8,
    VIBER_STATUS_SUSPENDED = 9,
    VIBER_STATUS_NO_WEBHOOK = 10,
    VIBER_STATUS_TOO_MANY = 12,
    VIBER_STATUS_DOC_MAX = 12
};

typedef enum viber_image_reason {
    VIBER_IMAGE_OK = 0,
    VIBER_IMAGE_MISSING = 1,
    VIBER_IMAGE_COUNT_OVER_LIMIT = 2,
    VIBER_IMAGE_REFERENCE_OVER_LIMIT = 3,
    VIBER_IMAGE_FORMAT_NOT_ACCEPTED = 4,
    VIBER_IMAGE_NOT_JPEG = 5
} viber_image_reason;

typedef struct viber_limits {
    uint32_t text_max_chars;
    uint32_t caption_max_chars;
    uint32_t image_max_bytes;
    uint32_t media_url_max_bytes;
    uint16_t media_formats;
    uint8_t image_max;
    uint8_t text_unlimited;
} viber_limits;

typedef struct viber_go_slot {
    uint64_t go_seq;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint16_t operation;
    uint8_t channel;
    uint8_t used;
    uint8_t answered;
    uint8_t reserved[7];
} viber_go_slot;

typedef struct viber_go_table {
    viber_go_slot slots[VIBER_GO_SLOTS];
    uint32_t next_slot;
    uint32_t reserved;
} viber_go_table;

typedef struct viber_state {
    viber_go_table gos;
} viber_state;

typedef struct viber_parsed {
    uint32_t status_code;
    uint8_t outcome;
    uint8_t exchanged;
    uint8_t token_bytes;
    uint8_t message_bytes;
    uint32_t retry_after_s;
    char message_token[VIBER_TOKEN_DIGITS_MAX + 1];
    char status_message[VIBER_STATUS_MSG_MAX + 1];
    uint8_t reserved[3];
} viber_parsed;

_Static_assert(sizeof(viber_limits) == 20, "viber_limits is 20 bytes");
_Static_assert(sizeof(viber_go_slot) == 40, "viber_go_slot is 40 bytes");
_Static_assert(sizeof(viber_go_table) == 168, "viber_go_table is 168 bytes");
_Static_assert(VIBER_TOKEN_DIGITS_MAX <= CHANNELS_DONE_REMOTE_ID_MAX, "token fits done remote_id");

#endif
