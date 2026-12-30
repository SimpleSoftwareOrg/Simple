#ifndef LIB_DS_ASKBOOK_TESTS_ASKBOOK_KIT_H
#define LIB_DS_ASKBOOK_TESTS_ASKBOOK_KIT_H

#include <stdint.h>

#include "lib/ds/askbook/askbook.h"

enum {
    KIT_PERSON = 7,
    KIT_OTHER = 8,
    KIT_OWNER = 1,
    KIT_ASKER = 40,
    KIT_ITEM = 500,
    KIT_PROJECT = 3,
    KIT_PAPER = 11,
    KIT_NEWER = 12,
    KIT_DECISION = 13,
    KIT_START_S = 1000000,
    KIT_MINUTES = 30,
    KIT_YEAR_S = 31536000,
    KIT_TICK_S = 3600,
    KIT_CHOICES = 3,
    KIT_RECOMMENDED = 2
};

__attribute__((warn_unused_result)) askbook_key kit_key(uint64_t seq);
__attribute__((warn_unused_result)) askbook_paper kit_paper(uint8_t mark);
__attribute__((warn_unused_result)) askbook_question askbook_kit_question(uint64_t seq, askbook_kind kind);
__attribute__((warn_unused_result)) askbook_question kit_choice(uint64_t seq, uint32_t person);
__attribute__((warn_unused_result)) askbook_rc askbook_kit_ask(askbook *book, const askbook_question *question);
__attribute__((warn_unused_result)) askbook_rc askbook_kit_ask_kind(askbook *book, uint64_t seq, askbook_kind kind);
__attribute__((warn_unused_result)) askbook_fact kit_word(uint64_t seq, askbook_answer answer);
__attribute__((warn_unused_result)) askbook_fact kit_decision(uint64_t seq, uint32_t choice);
__attribute__((warn_unused_result)) askbook_fact kit_take_back(uint64_t seq, uint32_t person);
__attribute__((warn_unused_result)) askbook_rc kit_say(askbook *book, uint64_t seq, askbook_answer answer);
__attribute__((warn_unused_result)) askbook_rc kit_silent(askbook *book, uint64_t seq, uint64_t time_s);
__attribute__((warn_unused_result)) askbook_rc kit_newer(askbook *book, uint64_t seq, uint8_t mark);
__attribute__((warn_unused_result)) askbook_rc kit_close_item(askbook *book, uint64_t item);
__attribute__((warn_unused_result)) askbook_rc kit_stop_version(askbook *book, uint8_t mark);
void kit_tick(askbook *book, uint64_t time_s);
void kit_year(askbook *book);
__attribute__((warn_unused_result)) const askbook_settlement *kit_settled(const askbook *book, uint64_t seq);

#endif
