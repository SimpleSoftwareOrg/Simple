#ifndef SYSTEMS_POSTING_CHANNELS_GBP_COMMON_GBP_COMMON_H
#define SYSTEMS_POSTING_CHANNELS_GBP_COMMON_GBP_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    GBP_CHANNEL_SLOT = 3,
    GBP_SERVICE = 3,
    GBP_SUMMARY_MAX_CHARS = 1500,
    GBP_TITLE_MAX_CHARS = 58,
    GBP_MEDIA_MAX = 1,
    GBP_URL_MAX_BYTES = 512,
    GBP_LANG_MAX_BYTES = 16,
    GBP_REMOTE_NAME_MAX = 128,
    GBP_SEARCH_URL_MAX = 512,
    GBP_ERROR_MSG_MAX = 128,
    GBP_LIST_PAGE_SIZE = 20,
    GBP_TOKEN_LIFE_MIN_S = 1,
    GBP_TOKEN_LIFE_MAX_S = 86400,
    GBP_PLAIN_EXPIRES_IN = 0,
    GBP_IMAGE_MAX_BYTES = 5242880,
    GBP_IMAGE_MIN_WIDTH = 250,
    GBP_IMAGE_MIN_HEIGHT = 250,
    GBP_ASPECT_PREF_X1000 = 1333,
    GBP_UTC_OFFSET_MIN_S = -43200,
    GBP_UTC_OFFSET_MAX_S = 50400
};

static const int64_t GBP_UTC_MAX = 7258032000;

typedef enum gbp_post_state {
    GBP_POST_NONE = 0,
    GBP_POST_LIVE = 1,
    GBP_POST_PROCESSING = 2,
    GBP_POST_REJECTED = 3,
    GBP_POST_OTHER = 4
} gbp_post_state;

typedef struct gbp_civil {
    int32_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hours;
    uint8_t minutes;
    uint8_t seconds;
    uint8_t reserved[3];
} gbp_civil;

__attribute__((warn_unused_result)) bool gbp_utc_valid(int64_t utc_s);
__attribute__((warn_unused_result)) bool gbp_offset_valid(int32_t offset_s);
__attribute__((warn_unused_result)) bool gbp_utc_to_civil(int64_t utc_s, int32_t offset_s, gbp_civil *out);
__attribute__((warn_unused_result)) bool gbp_parse_rfc3339_utc(core_str_t text, int64_t *out_utc);

__attribute__((warn_unused_result)) bool gbp_utf8_count(core_str_t text, size_t *out_count);
__attribute__((warn_unused_result)) bool gbp_valid_https_url(core_str_t url);
__attribute__((warn_unused_result)) bool gbp_valid_post_name(core_str_t name);
__attribute__((warn_unused_result)) bool gbp_valid_place_id(core_str_t place);
__attribute__((warn_unused_result)) core_str_t gbp_short_post_id(core_str_t name);
__attribute__((warn_unused_result)) core_str_t gbp_post_location(core_str_t name);

#endif
