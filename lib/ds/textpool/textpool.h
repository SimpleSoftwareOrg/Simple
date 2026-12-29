#ifndef LIB_DS_TEXTPOOL_TEXTPOOL_H
#define LIB_DS_TEXTPOOL_TEXTPOOL_H

#include <stdbool.h>
#include <stdint.h>

enum {
    TEXTPOOL_START_BYTES = 268435456,
    TEXTPOOL_START_ROWS = 131072,
    TEXTPOOL_START_LONGEST = 16777216,
    TEXTPOOL_DIGEST_BYTES = 32,
    TEXTPOOL_CHAINS = 3
};

typedef enum textpool_rc {
    TEXTPOOL_STORED,
    TEXTPOOL_SHARED,
    TEXTPOOL_WRONG_DIGEST,
    TEXTPOOL_TOO_LONG,
    TEXTPOOL_FULL
} textpool_rc;

typedef struct textpool_text {
    const uint8_t *bytes;
    uint32_t count;
} textpool_text;

typedef struct textpool_link {
    uint32_t before;
    uint32_t after;
} textpool_link;

typedef struct textpool_row {
    uint8_t digest[TEXTPOOL_DIGEST_BYTES];
    uint32_t place;
    uint32_t length;
    uint32_t uses;
    uint32_t bucket_first;
    uint32_t bucket_after;
    textpool_link links[TEXTPOOL_CHAINS];
} textpool_row;

_Static_assert(sizeof(textpool_row) == 76, "a row is 76 bytes");

typedef struct textpool_memory {
    uint8_t *bytes;
    textpool_row *rows;
    uint32_t byte_count;
    uint32_t row_count;
    uint32_t longest;
} textpool_memory;

typedef struct textpool {
    textpool_memory memory;
    uint32_t end;
    uint32_t stored_bytes;
    uint32_t used_bytes;
    textpool_link ends[TEXTPOOL_CHAINS];
} textpool;

void textpool_init(textpool *pool, const textpool_memory *memory);
__attribute__((warn_unused_result)) textpool_rc textpool_put(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES], textpool_text text);
__attribute__((warn_unused_result)) bool textpool_use(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool textpool_drop(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool textpool_get(const textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES], textpool_text *view);

#endif
