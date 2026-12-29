#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_NUMBER_RESOLVE_NUMBER_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_NUMBER_RESOLVE_NUMBER_H

#include "lib/base/core/str.h"
#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

typedef struct resolve_number_wish {
    message_number_place place;
    message_number_given given;
    uint8_t is_corrected;
    uint8_t reserved[7];
} resolve_number_wish;

__attribute__((warn_unused_result)) resolve_words_no resolve_number_of_send(const resolve_number_wish *wish, message_number *dest);
__attribute__((warn_unused_result)) resolve_words_no resolve_number_of_edit(const resolve_number_wish *wish, core_str_t known, message_number *dest);

#endif
