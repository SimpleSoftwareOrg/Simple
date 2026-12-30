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

static bool is_held(blobs *stores, const blobs_wanted *wanted) {
    uint32_t bytes = 0;
    return wanted->bytes == 0 || (blobs_window(stores, wanted->hash, &bytes) != NULL && bytes == wanted->bytes);
}

static const void *state_beside(const root_memory *memory, const evplan *folded) {
    const uint16_t front = memory->access.front;
    const uint16_t selector = evplan_selector_named(folded, front, memory->access.kept.selector);
    uint32_t bytes = 0;
    const void *state = selector == EVHOST_NONE ? NULL : evplan_state(folded, front, selector, &bytes);
    return bytes == memory->access.kept.state_bytes ? state : NULL;
}

bool root_kept_whole(const root_crew *crew, const evplan *folded, blobs *stores) {
    const root_memory *memory = crew->memory;
    const root_kept *kept = &memory->access.kept;
    const void *state;
    if (kept->selector == NULL || kept->wanted == NULL || memory->wiring.store_count == 0) return true;
    state = state_beside(memory, folded);
    for (uint32_t row = 0; state != NULL && row < kept->rows && row < MEND_ROWS_MAX; row++) {
        blobs_wanted wanted;
        if (kept->wanted(state, row, &wanted) && !is_held(stores, &wanted)) return false;
    }
    return true;
}

void root_kept_mend(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const root_kept *kept = &memory->access.kept;
    mend_tally tally = {.mended = 0, .lost = 0};
    const void *state;
    if (memory->shut || kept->selector == NULL || kept->wanted == NULL || memory->wiring.store_count == 0) return;
    state = root_state_named(memory, kept->selector, kept->state_bytes);
    if (state == NULL) return;
    for (uint32_t row = 0; row < kept->rows && row < MEND_ROWS_MAX; row++) mend_row(memory, state, row, &tally);
    say_mended(crew, &tally);
}
