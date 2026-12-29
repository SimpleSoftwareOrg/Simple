#ifndef SYSTEMS_POSTING_SHARED_POSTING_PICTURE_FORM_POSTING_PICTURE_FORM_H
#define SYSTEMS_POSTING_SHARED_POSTING_PICTURE_FORM_POSTING_PICTURE_FORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum posting_picture_form_why {
    POSTING_PICTURE_FORM_OK = 0,
    POSTING_PICTURE_FORM_ENDING = 1,
    POSTING_PICTURE_FORM_SETTING = 2,
    POSTING_PICTURE_FORM_UNKNOWN = 3,
    POSTING_PICTURE_FORM_NOT_LISTED = 16
} posting_picture_form_why;

enum { POSTING_PICTURE_FORM_SERVICE = 2, POSTING_PICTURE_FORM_FORMATS = 1 | 8 };

typedef enum posting_picture_form_format {
    POSTING_PICTURE_FORM_NO_FORMAT = 0,
    POSTING_PICTURE_FORM_JPEG = 1,
    POSTING_PICTURE_FORM_PNG = 2,
    POSTING_PICTURE_FORM_WEBP = 3,
    POSTING_PICTURE_FORM_GIF = 4,
    POSTING_PICTURE_FORM_BMP = 5,
    POSTING_PICTURE_FORM_TIFF = 6,
    POSTING_PICTURE_FORM_AVIF = 7,
    POSTING_PICTURE_FORM_HEIC = 8,
    POSTING_PICTURE_FORM_SVG = 9,
    POSTING_PICTURE_FORM_LAST = 9
} posting_picture_form_format;

enum {
    POSTING_PICTURE_FORM_TELEGRAM = 1,
    POSTING_PICTURE_FORM_GOOGLE = 3,
    POSTING_PICTURE_FORM_FACEBOOK = 4,
    POSTING_PICTURE_FORM_INSTAGRAM = 5
};

enum {
    POSTING_PICTURE_FORM_TELEGRAM_TAKES = 1 << POSTING_PICTURE_FORM_JPEG | 1 << POSTING_PICTURE_FORM_PNG,
    POSTING_PICTURE_FORM_GOOGLE_TAKES = 1 << POSTING_PICTURE_FORM_JPEG | 1 << POSTING_PICTURE_FORM_PNG,
    POSTING_PICTURE_FORM_FACEBOOK_TAKES = 1 << POSTING_PICTURE_FORM_JPEG | 1 << POSTING_PICTURE_FORM_PNG | 1 << POSTING_PICTURE_FORM_GIF |
                                          1 << POSTING_PICTURE_FORM_BMP | 1 << POSTING_PICTURE_FORM_TIFF,
    POSTING_PICTURE_FORM_INSTAGRAM_TAKES = 1 << POSTING_PICTURE_FORM_JPEG
};

typedef struct posting_picture_form_text {
    const char *start;
    const char *rest;
} posting_picture_form_text;

typedef struct posting_picture_form_rule {
    uint16_t formats;
    uint8_t service;
    uint8_t converted;
    uint8_t reserved[4];
} posting_picture_form_rule;

__attribute__((warn_unused_result)) bool posting_picture_form_is_jpeg(core_str_t address);
__attribute__((warn_unused_result)) uint8_t posting_picture_form_check(const posting_picture_form_rule *rule, core_str_t address);
__attribute__((warn_unused_result)) posting_picture_form_text posting_picture_form_words(uint8_t why);

#endif
