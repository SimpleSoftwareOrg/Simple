#ifndef LIB_DS_PURSEBOOK_SRC_PURSEBOOK_INTERNAL_H
#define LIB_DS_PURSEBOOK_SRC_PURSEBOOK_INTERNAL_H

#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"

enum { PURSEBOOK_NONE = PURSEBOOK_PURSES };

uint32_t pursebook_slot(const pursebook *book, uint64_t purse);
int32_t pursebook_month_of(uint64_t time_s);
void pursebook_turn(pursebook *book, uint64_t time_s);

#endif
