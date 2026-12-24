#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"

enum { ABSENT = 0, SHOWN_COUNT = NODEWORK_ENDED + 1, PHASE_COUNT = NODEBOOK_CLOSED + 1 };

static const nodebook_action actions[PHASE_COUNT][SHOWN_COUNT] = {
    [NODEBOOK_ORDERED] = {NODEBOOK_RUN, NODEBOOK_RUN, NODEBOOK_START, NODEBOOK_STORE},
    [NODEBOOK_STARTED] = {NODEBOOK_LOSE, NODEBOOK_LOSE, NODEBOOK_NOTHING, NODEBOOK_STORE},
    [NODEBOOK_STOPPING] = {NODEBOOK_STOP, NODEBOOK_STOP, NODEBOOK_START_AND_STOP, NODEBOOK_STORE},
    [NODEBOOK_STOPPING_STARTED] = {NODEBOOK_LOSE, NODEBOOK_LOSE, NODEBOOK_STOP, NODEBOOK_STORE},
    [NODEBOOK_CLOSED] = {NODEBOOK_RELEASE, NODEBOOK_STOP, NODEBOOK_STOP, NODEBOOK_FORGET},
};

bool nodebook_never_started(const nodebook_try *row) {
    return row->phase == NODEBOOK_ORDERED || row->phase == NODEBOOK_STOPPING;
}

bool nodebook_try_open(const nodebook_try *row) {
    return nodebook_never_started(row) || row->phase == NODEBOOK_STARTED || row->phase == NODEBOOK_STOPPING_STARTED;
}

bool nodebook_cause_is_result(uint8_t cause) {
    return cause == NODEWORK_CAUSE_EXIT || cause == NODEWORK_CAUSE_WALL || cause == NODEWORK_CAUSE_MEMORY ||
           cause == NODEWORK_CAUSE_DISK;
}

static bool digest_known(const uint8_t *digest) {
    static const uint8_t unknown[NODEWORK_DIGEST_BYTES];
    return memcmp(digest, unknown, sizeof unknown) != 0;
}

static bool other_work(const nodebook_try *row, const nodework_seen *seen) {
    if (!digest_known(row->spec_digest) || !digest_known(seen->spec_digest)) return false;
    return memcmp(row->spec_digest, seen->spec_digest, sizeof row->spec_digest) != 0;
}

static nodebook_action compare_open(const nodebook_try *row, const nodework_seen *seen) {
    if (other_work(row, seen)) return nodebook_never_started(row) ? NODEBOOK_REFUSE : NODEBOOK_LOSE;
    if (seen->phase == NODEWORK_ENDED && seen->cause == NODEWORK_CAUSE_NONE) return NODEBOOK_LOSE;
    return actions[row->phase][seen->phase];
}

nodebook_action nodebook_compare(const nodebook_try *row, const nodework_seen *seen) {
    bool open = row != NULL && nodebook_try_open(row);
    if (seen == NULL) return actions[open ? row->phase : NODEBOOK_CLOSED][ABSENT];
    if (seen->key.epoch != NODEBOOK_EPOCH || seen->phase > NODEWORK_ENDED) return NODEBOOK_NOTHING;
    return open ? compare_open(row, seen) : actions[NODEBOOK_CLOSED][seen->phase];
}
