#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

bool icash_seen_open(const icash_seen_rows *seen, uint32_t listed) {
    return seen != NULL && seen->full == 0 && seen->overflow == 0 && listed <= ICASH_SEEN_CAP;
}

bool icash_seen_same(const icash_seen_rows *seen, const pos_put_item *put, const pos_put_name *name) {
    const icash_seen_row *row = icash_seen_find(seen, put->pos_id);
    if (row == NULL || icash_seen_between(seen, put->prev_pos_id, put->pos_id) != 0) return false;
    if (row->item != icash_seen_digest(put, sizeof *put)) return false;
    return name == NULL || row->name == icash_seen_digest(name, sizeof *name);
}

uint32_t icash_seen_copies(const icash_seen_rows *seen, const pos_put_item *put) {
    uint32_t vanished = icash_seen_between(seen, put->prev_pos_id, put->pos_id);
    uint32_t copies = (vanished + ICASH_SEEN_GONE_PER_PUT - 1u) / ICASH_SEEN_GONE_PER_PUT;
    return copies == 0 ? 1u : copies;
}
