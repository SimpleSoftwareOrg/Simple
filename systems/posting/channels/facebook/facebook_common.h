#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_COMMON_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_FACEBOOK_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

static const char FACEBOOK_GRAPH_VERSION[] = "v26.0";
static const char FACEBOOK_GRAPH_HOST[] = "graph.facebook.com";
static const char FACEBOOK_SECRET_PAGE_TOKEN[] = "FACEBOOK_PAGE_TOKEN";
static const char FACEBOOK_IDENTITY_PAGE_ID[] = "FACEBOOK_PAGE_ID";
static const char FACEBOOK_CONTENT_TYPE_FORM[] = "application/x-www-form-urlencoded";

enum {
    FACEBOOK_CHANNEL_SLOT = CHANNELS_SLOT_SOCIAL_FEED,
    FACEBOOK_SERVICE = CHANNELS_SERVICE_SOCIAL_FEED,
    FACEBOOK_TEXT_MAX_CHARS = 63206,
    FACEBOOK_CAPTION_MAX_CHARS = 63206,
    FACEBOOK_V1_TEXT_MAX_BYTES = 8192,
    FACEBOOK_BODY_MAX_BYTES = 16384,
    FACEBOOK_LINK_MAX_BYTES = 2048,
    FACEBOOK_IMAGE_URL_MAX_BYTES = 2048,
    FACEBOOK_PAGE_ID_MAX_BYTES = 32,
    FACEBOOK_POST_ID_MAX_BYTES = 128,
    FACEBOOK_DONE_REMOTE_ID_MAX = CHANNELS_DONE_REMOTE_ID_MAX,
    FACEBOOK_SCHED_MIN_S = 600,
    FACEBOOK_SCHED_MAX_S = 2592000,
    FACEBOOK_CHECK_LIMIT = 10,
    FACEBOOK_CHECK_PREFIX_BYTES = 64,
    FACEBOOK_ERROR_MSG_MAX_BYTES = 256,
    FACEBOOK_RATE_DEFAULT_WAIT_S = 360,
    FACEBOOK_WAIT_MAX_S = 3600
};

enum {
    FACEBOOK_ERR_API_UNKNOWN_1 = 1,
    FACEBOOK_ERR_API_UNKNOWN_2 = 2,
    FACEBOOK_ERR_CAPABILITY = 3,
    FACEBOOK_ERR_RATE_APP = 4,
    FACEBOOK_ERR_PERMISSION = 10,
    FACEBOOK_ERR_RATE_USER = 17,
    FACEBOOK_ERR_RATE_PAGE = 32,
    FACEBOOK_ERR_PARAM = 100,
    FACEBOOK_ERR_SESSION = 102,
    FACEBOOK_ERR_SIGNATURE = 104,
    FACEBOOK_ERR_TOKEN = 190,
    FACEBOOK_ERR_PERM_FIRST = 200,
    FACEBOOK_ERR_PERM_LAST = 299,
    FACEBOOK_ERR_IMAGE = 324,
    FACEBOOK_ERR_POLICY = 368,
    FACEBOOK_ERR_DUPLICATE = 506,
    FACEBOOK_ERR_RATE_CUSTOM = 613,
    FACEBOOK_ERR_RATE_PAGE_CALLS = 80001,
    FACEBOOK_ERR_LINK = 1609005,
    FACEBOOK_SUBCODE_NO_PAGE_RIGHT = 2853006
};

enum {
    FACEBOOK_DRIVER_ANSWERED = 0,
    FACEBOOK_DRIVER_UNREACHABLE = 1,
    FACEBOOK_DRIVER_TLS = 2,
    FACEBOOK_DRIVER_TIMEOUT = 3,
    FACEBOOK_DRIVER_TOO_LARGE = 4,
    FACEBOOK_DRIVER_BAD_ANSWER = 5,
    FACEBOOK_DRIVER_NO_SECRET = 6,
    FACEBOOK_DRIVER_BUSY = 7,
    FACEBOOK_DRIVER_NO_ROOM = 8,
    FACEBOOK_DRIVER_AGAIN = 9,
    FACEBOOK_DRIVER_KEY_LOCKED = 12,
    FACEBOOK_DRIVER_KEY_AWAY = 13
};

__attribute__((warn_unused_result)) bool facebook_is_digits(core_str_t text);
__attribute__((warn_unused_result)) bool facebook_is_post_id(core_str_t text);
__attribute__((warn_unused_result)) bool facebook_is_compound_post_id(core_str_t text);
__attribute__((warn_unused_result)) bool facebook_is_post_of(core_str_t post_id, core_str_t page_id);
__attribute__((warn_unused_result)) bool facebook_is_https_url(core_str_t text, size_t max_bytes);
__attribute__((warn_unused_result)) bool facebook_count_utf8_chars(core_str_t text, size_t *char_count);
__attribute__((warn_unused_result)) size_t facebook_utf8_cut_len(core_str_t text, size_t max_bytes);
__attribute__((warn_unused_result)) bool facebook_parse_iso_utc(core_str_t text, int64_t *utc_seconds);

#endif
