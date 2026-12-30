#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

static bool same_layout(const ev_entry *left, const ev_entry *right) {
    uint8_t left_hash[EVCAT_HASH_BYTES];
    uint8_t right_hash[EVCAT_HASH_BYTES];
    if (!evcat_entry_hash(left, left_hash) || !evcat_entry_hash(right, right_hash)) return false;
    return memcmp(left_hash, right_hash, EVCAT_HASH_BYTES) == 0;
}

const ev_entry *evgraft_entry_known(const ev_system *const *apps, uint16_t app_count, const ev_entry *entry) {
    evgraft_walk_ctx ctx = {.apps = apps, .app_count = app_count};
    evcat_report layout;
    const ev_entry *known;
    if (entry == NULL || (apps == NULL && app_count > 0)) return NULL;
    if (evgraft_check_entry_bounds(entry, EVGRAFT_NONE, EVGRAFT_NONE, NULL) != EVGRAFT_OK) return NULL;
    if (evcat_entry_check(entry, &layout) != EVCAT_OK) return NULL;
    known = evgraft_find_app_entry(&ctx, entry->name, NULL);
    return known != NULL && same_layout(entry, known) ? known : NULL;
}
