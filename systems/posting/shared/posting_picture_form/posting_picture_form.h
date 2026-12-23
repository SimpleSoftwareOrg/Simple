#ifndef SYSTEMS_POSTING_SHARED_POSTING_PICTURE_FORM_POSTING_PICTURE_FORM_H
#define SYSTEMS_POSTING_SHARED_POSTING_PICTURE_FORM_POSTING_PICTURE_FORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum posting_picture_form_why {
    POSTING_PICTURE_FORM_OK = 0,
    POSTING_PICTURE_FORM_ENDING = 1,
    POSTING_PICTURE_FORM_SETTING = 2
} posting_picture_form_why;

enum { POSTING_PICTURE_FORM_SERVICE = 2, POSTING_PICTURE_FORM_FORMATS = 1 | 8 };

typedef struct posting_picture_form_rule {
    uint16_t formats;
    uint8_t service;
    uint8_t reserved[5];
} posting_picture_form_rule;

bool posting_picture_form_is_jpeg(core_str_t address);
uint8_t posting_picture_form_check(const posting_picture_form_rule *rule, core_str_t address);
const char *posting_picture_form_words(uint8_t why);

#endif
