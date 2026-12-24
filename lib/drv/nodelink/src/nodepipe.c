#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodelink/nodepipe.h"

enum { NODEPIPE_LENGTH_BYTES = 4 };

typedef struct nodepipe_piece {
    const unsigned char *bytes;
    uint32_t len;
    uint32_t used;
} nodepipe_piece;

static uint32_t nodepipe_length(const nodepipe *pipe) {
    uint32_t length = 0;
    memcpy(&length, pipe->bytes, sizeof length);
    return length;
}

static void nodepipe_fill(nodepipe *pipe, uint32_t goal, nodepipe_piece *piece) {
    uint32_t room = goal > pipe->have ? goal - pipe->have : 0u;
    uint32_t left = piece->len - piece->used;
    uint32_t taken = left < room ? left : room;
    if (taken == 0u) {
        return;
    }
    memcpy(pipe->bytes + pipe->have, piece->bytes + piece->used, taken);
    pipe->have += taken;
    piece->used += taken;
}

bool nodepipe_add(nodepipe *pipe, const unsigned char *bytes, uint32_t len, uint32_t *used) {
    nodepipe_piece piece = {.bytes = bytes, .len = len};
    bool possible = true;
    nodepipe_fill(pipe, NODEPIPE_LENGTH_BYTES, &piece);
    if (pipe->have >= NODEPIPE_LENGTH_BYTES) {
        uint32_t length = nodepipe_length(pipe);
        possible = length >= NODEFRAME_HEAD_BYTES && length <= NODEFRAME_MOST_BYTES;
        nodepipe_fill(pipe, possible ? length : 0u, &piece);
    }
    *used = piece.used;
    return possible;
}

const unsigned char *nodepipe_frame(const nodepipe *pipe, uint32_t *len) {
    bool whole = pipe->have >= NODEFRAME_HEAD_BYTES && pipe->have == nodepipe_length(pipe);
    *len = whole ? pipe->have : 0u;
    return whole ? pipe->bytes : NULL;
}

void nodepipe_next(nodepipe *pipe) {
    uint32_t len = 0;
    if (nodepipe_frame(pipe, &len) != NULL) {
        pipe->have = 0;
    }
}
