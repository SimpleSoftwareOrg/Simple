#include "lib/mod/landing/catalog/landing_checks.h"

#include <stddef.h>

#include "lib/mod/landing/catalog/src/landing_pairs.h"
#include "lib/mod/landing/catalog/src/landing_rules.h"

static bool fits(const landing_pairs *pairs, const ev_entry *entry, ev_bytes payload) {
    for (const landing_pairs *one = pairs; one->entry != NULL; one++) {
        if (one->entry == entry) return one->fits(payload);
    }
    return true;
}

bool landing_sound(const ev_entry *entry, ev_bytes payload) {
    if (payload.len < entry->fixed_bytes || !landing_rules_hold(entry, payload.bytes)) return false;
    return fits(landing_change_pairs, entry, payload) && fits(landing_proof_pairs, entry, payload) && fits(landing_line_pairs, entry, payload);
}
