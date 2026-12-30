#ifndef LIB_DS_TEXTPOOL_SRC_TEXTPOOL_INTERNAL_H
#define LIB_DS_TEXTPOOL_SRC_TEXTPOOL_INTERNAL_H

#include <stdint.h>

#include "lib/ds/textpool/textpool.h"

typedef enum textpool_chain { TEXTPOOL_FREE, TEXTPOOL_PLACED, TEXTPOOL_UNUSED } textpool_chain;

__attribute__((warn_unused_result)) textpool_row *textpool_row_at(const textpool *pool, uint32_t link);
void textpool_append(textpool *pool, textpool_chain chain, uint32_t link);
void textpool_take(textpool *pool, textpool_chain chain, uint32_t link);
__attribute__((warn_unused_result)) uint32_t textpool_find(const textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]);
void textpool_enter(textpool *pool, uint32_t link);
void textpool_forget(textpool *pool, uint32_t link);

#endif
