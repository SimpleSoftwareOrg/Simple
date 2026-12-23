#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_NUMBER_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_NUMBER_H

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

typedef struct posting_ask_number_wish {
    const publications_record *record;
    message_number_given given;
    uint8_t service;
    uint8_t is_edit;
    uint8_t reserved[6];
} posting_ask_number_wish;

resolve_words_no posting_ask_number_of(const posting_ask_run *run, const posting_ask_number_wish *wish, message_number *dest);
bool posting_ask_number_has_place(const posting_ask_run *run, const publications_record *record);

#endif
