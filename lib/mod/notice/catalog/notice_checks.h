#ifndef LIB_MOD_NOTICE_CATALOG_NOTICE_CHECKS_H
#define LIB_MOD_NOTICE_CATALOG_NOTICE_CHECKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/notice/catalog/notice_catalog.h"

bool notice_text_fits(uint8_t text_seal, uint32_t bytes, uint32_t plain_most);
bool notice_raise_holds(const notice_raise *raise);
bool notice_answer_holds(const notice_answer *answer);
bool notice_answered_holds(const notice_answered *answered);

#endif
