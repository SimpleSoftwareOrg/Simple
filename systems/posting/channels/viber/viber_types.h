#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_TYPES_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_TYPES_H

#include <stdint.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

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
    VIBER_STATUS_BLOCKED = 7,
    VIBER_STATUS_NOT_ALLOWED = 10,
    VIBER_STATUS_TOO_MANY = 12,
    VIBER_STATUS_DOC_MAX = 12
};

enum {
    VIBER_ERR_NONE = 0,
    VIBER_ERR_NOT_SUPPORTED = 9001,
    VIBER_ERR_BAD_SERVICE = 9002,
    VIBER_ERR_BAD_OPERATION = 9003,
    VIBER_ERR_NO_CONFIG = 9004,
    VIBER_ERR_MISMATCHED_DRAFT = 9005,
    VIBER_ERR_BAD_MEMBER_ID = 9006,
    VIBER_ERR_EMPTY_TEXT = 9007,
    VIBER_ERR_TEXT_TOO_LONG = 9008,
    VIBER_ERR_CAPTION_TOO_LONG = 9009,
    VIBER_ERR_BAD_UTF8 = 9010,
    VIBER_ERR_TOO_MANY_IMAGES = 9011,
    VIBER_ERR_MEDIA_URL_TOO_LONG = 9012,
    VIBER_ERR_BAD_MEDIA_URL = 9013,
    VIBER_ERR_BAD_MEDIA_FORMAT = 9014,
    VIBER_ERR_IMAGE_TOO_LARGE = 9015,
    VIBER_ERR_BODY_TOO_LARGE = 9016
};

typedef struct viber_limits {
    uint32_t text_max_chars;
    uint32_t caption_max_chars;
    uint32_t image_max_bytes;
    uint32_t media_url_max_bytes;
    uint16_t media_formats;
    uint8_t image_max;
    uint8_t text_unlimited;
} viber_limits;

typedef struct viber_config {
    editorial_channel_desc desc;
    uint8_t has_desc;
    uint8_t member_id_bytes;
    uint8_t reserved[6];
    char member_id[VIBER_MEMBER_ID_MAX];
} viber_config;

typedef struct viber_draft {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t revision;
    uint32_t image_size_bytes;
    uint16_t text_bytes;
    uint16_t media_bytes;
    uint8_t image_count;
    uint8_t media_format;
    uint8_t reserved[2];
    char text[EDITORIAL_TEXT_MAX];
    char media[VIBER_MEDIA_URL_MAX];
} viber_draft;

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
_Static_assert(sizeof(viber_config) == 144, "viber_config is 144 bytes");
_Static_assert(sizeof(viber_draft) == 10224, "viber_draft is 10224 bytes");
_Static_assert(VIBER_TOKEN_DIGITS_MAX <= CHANNELS_DONE_REMOTE_ID_MAX, "token fits done remote_id");

#endif
