#include "apps/club/clubd/clubd_kept.h"

#include <string.h>

#include "lib/mod/mcpserve/mcpserve.h"

_Static_assert(MCPSERVE_HASH_BYTES == IO_HASH_BYTES, "a kept answer is named as a blob is");

bool clubd_kept_wanted(const void *state, uint32_t row, blobs_wanted *wanted) {
    const mcpserve_kept *kept = state;
    const mcpserve_kept_row *line;
    if (row >= MCPSERVE_KEPT_ROWS) return false;
    line = &kept->rows[row];
    if (line->phase != MCPSERVE_KEPT_STORED) return false;
    memset(wanted, 0, sizeof *wanted);
    wanted->stream = line->stream;
    wanted->bytes = line->bytes;
    memcpy(wanted->hash, line->hash, IO_HASH_BYTES);
    return true;
}
