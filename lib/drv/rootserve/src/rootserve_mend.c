#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

enum { MEND_ROWS_MAX = 64 };

typedef struct mend_tally {
    uint32_t mended;
    uint32_t lost;
} mend_tally;

static void say_mended(const root_crew *crew, const mend_tally *tally) {
    core_buf_t line;
    if (tally->mended == 0 && tally->lost == 0) return;
    root_line_open(crew, &line);
    root_line_put(&line, "blobs: rebuilt ");
    core_buf_put_u64(&line, tally->mended);
    root_line_put(&line, " kept answers from events.raw; ");
    core_buf_put_u64(&line, tally->lost);
    root_line_put(&line, " not found there");
    root_line_say(crew, &line, tally->lost > 0);
}

static void mend_row(root_memory *memory, const void *state, uint32_t row, mend_tally *tally) {
    const root_kept *kept = &memory->access.kept;
    blobs_wanted wanted;
    blobs_mend_rc result;
    if (!kept->wanted(state, row, &wanted)) return;
    wanted.system = memory->access.front;
    result = blobs_mend(&memory->stores, &wanted);
    if (result == BLOBS_MENDED) tally->mended++;
    if (result == BLOBS_LOST) tally->lost++;
}

void root_kept_mend(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const root_kept *kept = &memory->access.kept;
    mend_tally tally = {.mended = 0, .lost = 0};
    const void *state;
    if (kept->selector == NULL || kept->wanted == NULL || memory->wiring.store_count == 0) return;
    state = root_state_named(memory, kept->selector, kept->state_bytes);
    if (state == NULL) return;
    for (uint32_t row = 0; row < kept->rows && row < MEND_ROWS_MAX; row++) mend_row(memory, state, row, &tally);
    say_mended(crew, &tally);
}
