#ifndef LIB_DS_SHARESPLIT_SRC_SHARESPLIT_INTERNAL_H
#define LIB_DS_SHARESPLIT_SRC_SHARESPLIT_INTERNAL_H

#include <stdint.h>

#include "lib/ds/sharesplit/sharesplit.h"

__attribute__((warn_unused_result)) sharesplit_expected sharesplit_usual(const sharesplit_book *book, uint64_t list_price);
void sharesplit_enter(sharesplit_book *book, uint64_t list_price, uint64_t rise_ppm);

#endif
