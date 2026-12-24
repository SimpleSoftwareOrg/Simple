#ifndef LIB_DS_PURSEBOOK_SRC_PURSEBOOK_INTERNAL_H
#define LIB_DS_PURSEBOOK_SRC_PURSEBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"

enum { PURSEBOOK_NONE = PURSEBOOK_PURSES, PURSEBOOK_DAY_S = 86400 };

typedef enum { TOLD_NOTHING = 0, TOLD_ANSWERS, TOLD_WHOLE_RUN, TOLD_NOTHING_AT_END } pursebook_told;

uint32_t pursebook_slot(const pursebook *book, uint64_t purse);
int32_t pursebook_month_of(uint64_t time_s);
uint64_t pursebook_plus(uint64_t left, uint64_t right);
uint64_t pursebook_parent_of(const pursebook *book, uint64_t purse);
bool pursebook_is_live(const pursebook_run *run);
bool pursebook_is_open(const pursebook *book, uint64_t purse);
pursebook_run *pursebook_run_of(pursebook *book, uint64_t run);
void pursebook_hold(pursebook *book, uint64_t purse, pursebook_share *share, uint64_t amount);
void pursebook_turn(pursebook *book, uint64_t time_s);

#endif
