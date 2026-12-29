#ifndef LIB_DS_ASKBOOK_TESTS_ASKBOOK_GRANT_KIT_H
#define LIB_DS_ASKBOOK_TESTS_ASKBOOK_GRANT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum {
    ASKBOOK_GRANT_KIT_ACT = 890,
    ASKBOOK_GRANT_KIT_NUMBER = 900,
    ASKBOOK_GRANT_KIT_TIMES = 3,
    ASKBOOK_GRANT_KIT_DAYS = 60,
    ASKBOOK_GRANT_KIT_UNTIL_S = KIT_START_S + ASKBOOK_GRANT_KIT_DAYS * ASKBOOK_DAY_S,
    ASKBOOK_GRANT_KIT_WORDS_LEN = 19
};

__attribute__((warn_unused_result)) askbook_giving *askbook_grant_kit_giving(uint64_t number, askbook_kind kind);
__attribute__((warn_unused_result)) askbook_question askbook_grant_kit_question(uint64_t seq, askbook_kind kind, askbook_standing standing);
__attribute__((warn_unused_result)) askbook_rc askbook_grant_kit_ask_at(askbook *book, const askbook_question *question, uint64_t time_s);
__attribute__((warn_unused_result)) askbook_rc askbook_grant_kit_back(askbook *book, uint64_t number, uint32_t person, uint64_t time_s);
__attribute__((warn_unused_result)) askbook_rc askbook_grant_kit_back_owner(askbook *book, uint64_t number, uint32_t person, uint64_t time_s);
__attribute__((warn_unused_result)) askbook_how askbook_grant_kit_how(const askbook *book, uint64_t seq);

#endif
