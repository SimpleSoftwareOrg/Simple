#ifndef LIB_DRV_BOOKCOPY_SRC_BOOKCOPY_PARTS_H
#define LIB_DRV_BOOKCOPY_SRC_BOOKCOPY_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/bookcopy/bookcopy.h"

enum {
    BOOKCOPY_OFFER = 257,
    BOOKCOPY_HAVE = 258,
    BOOKCOPY_WIRE_BYTES = 64,
    BOOKCOPY_SUM_BYTES = 4,
    BOOKCOPY_FILE_BOOK = 0,
    BOOKCOPY_FILE_NEXT = 1,
    BOOKCOPY_FILE_BEFORE = 2,
    BOOKCOPY_FILE_NUMBER = 3
};

typedef struct bookcopy_wire {
    uint32_t length;
    uint16_t kind;
    uint16_t zero;
    uint8_t sum[BOOKCOPY_SUM_BYTES];
    uint32_t rest;
    bookcopy_book book;
} bookcopy_wire;

_Static_assert(sizeof(bookcopy_wire) == BOOKCOPY_WIRE_BYTES, "wire frame is 64 bytes");

__attribute__((warn_unused_result)) bool bookcopy_book_sound(const bookcopy_book *book);
__attribute__((warn_unused_result)) bool bookcopy_book_zero(const bookcopy_book *book);
__attribute__((warn_unused_result)) bool bookcopy_same_book(const bookcopy_book *left, const bookcopy_book *right);
__attribute__((warn_unused_result)) bool bookcopy_digest_matches(const unsigned char *bytes, uint32_t count, const uint8_t digest[BOOKCOPY_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool bookcopy_config_sound(const bookcopy_config *config);
__attribute__((warn_unused_result)) uint32_t bookcopy_peer_of(const bookcopy_config *config, uint16_t machine);
__attribute__((warn_unused_result)) uint32_t bookcopy_wire_write(unsigned char *frame, uint16_t kind, const bookcopy_book *book);
__attribute__((warn_unused_result)) uint16_t bookcopy_wire_read(const unsigned char *frame, uint32_t length, bookcopy_book *book);
__attribute__((warn_unused_result)) bool bookcopy_store(bookcopy_receiver *receiver);

#endif
