#ifndef LIB_EDGE_USEMARK_TESTS_USEMARK_KIT_H
#define LIB_EDGE_USEMARK_TESTS_USEMARK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/usemark/usemark.h"

enum { USEMARK_KIT_SEALED_BYTES = USEMARK_TICKET_BYTES - USEMARK_SEAL_BYTES };

typedef struct usemark_kit_paper {
    uint8_t bytes[USEMARK_TICKET_BYTES];
    char text[USEMARK_TICKET_SIGNS];
} usemark_kit_paper;

extern const uint8_t usemark_kit_key[USEMARK_KEY_BYTES];
extern const uint8_t usemark_kit_next_key[USEMARK_KEY_BYTES];
extern const uint8_t usemark_kit_zero_key[USEMARK_KEY_BYTES];

__attribute__((warn_unused_result)) usemark_wish usemark_kit_wish(void);

__attribute__((warn_unused_result)) usemark_wish usemark_kit_wish_for_taps(void);

__attribute__((warn_unused_result)) bool usemark_kit_all_bytes(const void *bytes, size_t length, uint8_t value);

void usemark_kit_write(usemark_kit_paper *paper);

__attribute__((warn_unused_result)) bool usemark_kit_seal(const uint8_t *key, usemark_kit_paper *paper);

__attribute__((warn_unused_result)) bool usemark_kit_made(const uint8_t *key, const usemark_wish *wish, usemark_kit_paper *paper);

__attribute__((warn_unused_result)) usemark_answer usemark_kit_read(const uint8_t *key, const usemark_kit_paper *paper, usemark_fields *fields);

#endif
