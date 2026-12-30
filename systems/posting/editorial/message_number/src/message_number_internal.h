#ifndef SYSTEMS_POSTING_EDITORIAL_MESSAGE_NUMBER_SRC_MESSAGE_NUMBER_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_MESSAGE_NUMBER_SRC_MESSAGE_NUMBER_INTERNAL_H

#include "systems/posting/editorial/message_number/message_number.h"

typedef enum message_link_chat {
    MESSAGE_LINK_NONE = 0,
    MESSAGE_LINK_SAME = 1,
    MESSAGE_LINK_OTHER = 2,
    MESSAGE_LINK_OPEN = 3
} message_link_chat;

typedef struct message_link {
    core_str_t number;
    message_link_chat chat;
    uint8_t reserved[4];
} message_link;

__attribute__((warn_unused_result)) bool message_number_digits(core_str_t text);
__attribute__((warn_unused_result)) core_str_t message_number_after(core_str_t text, char sign);
__attribute__((warn_unused_result)) message_link message_link_read(core_str_t url, core_str_t home);

#endif
