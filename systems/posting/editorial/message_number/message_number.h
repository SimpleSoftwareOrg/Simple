#ifndef SYSTEMS_POSTING_EDITORIAL_MESSAGE_NUMBER_MESSAGE_NUMBER_H
#define SYSTEMS_POSTING_EDITORIAL_MESSAGE_NUMBER_MESSAGE_NUMBER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { MESSAGE_NUMBER_MAX = 36 };

typedef enum message_number_service {
    MESSAGE_NUMBER_NONE = 0,
    MESSAGE_NUMBER_BOT = 1,
    MESSAGE_NUMBER_FEED = 2,
    MESSAGE_NUMBER_BUSINESS = 3
} message_number_service;

typedef enum message_number_why {
    MESSAGE_NUMBER_OK = 0,
    MESSAGE_NUMBER_BAD = 1,
    MESSAGE_NUMBER_TWO = 2,
    MESSAGE_NUMBER_ELSEWHERE = 3,
    MESSAGE_NUMBER_ASK = 4
} message_number_why;

typedef struct message_number_place {
    core_str_t home;
    core_str_t location;
    message_number_service service;
    uint8_t is_unknown;
    uint8_t reserved[3];
} message_number_place;

typedef struct message_number_given {
    core_str_t message;
    core_str_t url;
} message_number_given;

typedef struct message_number {
    char text[MESSAGE_NUMBER_MAX];
    uint8_t len;
} message_number;

__attribute__((warn_unused_result)) message_number_why message_number_read(const message_number_place *place, const message_number_given *given,
                                                                           message_number *dest);
__attribute__((warn_unused_result)) bool message_number_keep(core_str_t number, message_number *dest);
__attribute__((warn_unused_result)) core_str_t message_number_text(const message_number *number);
__attribute__((warn_unused_result)) core_str_t message_number_home(core_str_t stored);
__attribute__((warn_unused_result)) core_str_t message_number_shown(core_str_t stored);
__attribute__((warn_unused_result)) bool message_number_same(core_str_t left, core_str_t right, bool one_place);

#endif
