#ifndef LIB_DRV_NODEFRAME_NODEFRAME_H
#define LIB_DRV_NODEFRAME_NODEFRAME_H

#include <stdint.h>

#include "lib/mod/nodework/catalog/nodework_catalog.h"

enum { NODEFRAME_HEAD_BYTES = 8, NODEFRAME_MOST_BYTES = 4096 };

enum { NODEFRAME_REPORT = 0, NODEFRAME_WANT = 1, NODEFRAME_REFUSED = 2, NODEFRAME_BEAT = 3 };

typedef enum nodeframe_rc {
    NODEFRAME_OK = 0,
    NODEFRAME_LENGTH,
    NODEFRAME_ZERO,
    NODEFRAME_ENTRY,
    NODEFRAME_BODY
} nodeframe_rc;

typedef struct nodeframe_body {
    const unsigned char *bytes;
    uint32_t len;
    uint16_t entry;
} nodeframe_body;

__attribute__((warn_unused_result)) nodeframe_rc nodeframe_write(unsigned char frame[NODEFRAME_MOST_BYTES], uint32_t *len, const nodeframe_body *body);
__attribute__((warn_unused_result)) nodeframe_rc nodeframe_read(const unsigned char *frame, uint32_t len, nodeframe_body *body);

#endif
