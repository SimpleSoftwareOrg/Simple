#ifndef LIB_DS_PURSEBOOK_TESTS_PURSEBOOK_KIT_H
#define LIB_DS_PURSEBOOK_TESTS_PURSEBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"

enum {
    KIT_KEY = 11,
    KIT_OTHER = 12,
    KIT_ABOVE = 10,
    KIT_PERSON = 7,
    KIT_RUN = 100,
    KIT_LIMIT = 1000,
    KIT_DAY_S = 86400,
    KIT_NEW_YEAR = 20819,
    KIT_NOW = 1797336000,
    KIT_JANUARY = KIT_NEW_YEAR * KIT_DAY_S
};

__attribute__((warn_unused_result)) pursebook *pursebook_kit_begin(void);
__attribute__((warn_unused_result)) pursebook *pursebook_kit_open(pursebook_period period);
__attribute__((warn_unused_result)) pursebook *pursebook_kit_family(uint64_t above, uint64_t each);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_say(uint64_t purse, uint64_t limit, pursebook_period period, uint64_t time_s);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_reserve(uint64_t run, uint64_t purse, uint64_t most);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_reserve_at(uint64_t run, uint64_t purse, uint64_t most, uint64_t time_s);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_use(uint64_t run, uint64_t number, uint64_t amount);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_use_at(uint64_t run, uint64_t number, uint64_t amount, uint64_t time_s);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_whole_at(uint64_t run, uint64_t amount, uint64_t time_s);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_whole(uint64_t run, uint64_t amount);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_end(uint64_t run);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_end_job_at(uint64_t run, uint64_t time_s);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_note(uint64_t purse, uint64_t number, uint64_t amount);
__attribute__((warn_unused_result)) pursebook_rc pursebook_kit_note_at(uint64_t number, uint64_t amount, uint64_t until_us, uint64_t time_s);
__attribute__((warn_unused_result)) pursebook_view pursebook_kit_look(uint64_t purse);
__attribute__((warn_unused_result)) pursebook_view pursebook_kit_look_at(uint64_t purse, uint64_t time_s);
void pursebook_kit_remember(void);
__attribute__((warn_unused_result)) bool pursebook_kit_unchanged(void);

#endif
