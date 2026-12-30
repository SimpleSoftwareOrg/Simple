#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/src/evlink_internal.h"

evlink_rc evlink_check_name(const ev_system *system, const unsigned char *stored) {
    unsigned char expected[EVLINK_NAME_BYTES];
    evlink_name_field(system->name, expected);
    return memcmp(expected, stored, EVLINK_NAME_BYTES) == 0 ? EVLINK_OK : EVLINK_SYSTEMS;
}

static evlink_rc head_matches(const evlink *links, const ev_catalog *catalog, uint32_t entries,
                              const unsigned char *stored) {
    uint8_t head[EVCAT_HASH_BYTES];
    if (!evlink_catalog_head(links, catalog, (uint16_t)entries, head)) return EVLINK_CATALOG;
    return memcmp(head, stored, EVCAT_HASH_BYTES) == 0 ? EVLINK_OK : EVLINK_CATALOG;
}

static evlink_rc frame_catalog(const unsigned char *bytes, uint32_t *lowest) {
    uint16_t scope = core_load_le16(bytes);
    if (scope < *lowest || scope >= EV_SCOPE_COUNT || core_load_le16(bytes + EVLINK_CATALOG_ZERO_AT) != 0) return EVLINK_CORRUPT;
    *lowest = (uint32_t)scope + 1u;
    return core_load_le32(bytes + EVLINK_CATALOG_ENTRIES_AT) > EV_MAX_ENTRIES ? EVLINK_CATALOG : EVLINK_OK;
}

static evlink_rc check_listed(evlink_pass *pass, const ev_system *system, const unsigned char *bytes) {
    const ev_catalog *catalog = evlink_catalog_of(system, core_load_le16(bytes));
    uint32_t entries = core_load_le32(bytes + EVLINK_CATALOG_ENTRIES_AT);
    if (catalog != NULL && entries <= catalog->entry_count) {
        return head_matches(pass->links, catalog, entries, bytes + EVLINK_CATALOG_HEAD_AT);
    }
    if (pass->links->args.replay) return EVLINK_CATALOG;
    pass->ahead++;
    return pass->ahead > EVLINK_AHEAD_MAX ? EVLINK_CATALOG : EVLINK_OK;
}

evlink_rc evlink_check_catalogs(evlink_pass *pass, const ev_system *system, const evlink_listed *listed) {
    uint32_t lowest = 0;
    uint16_t index;
    for (index = 0; index < listed->catalogs; index++) {
        const unsigned char *bytes = listed->catalog_bytes + (uint32_t)index * EVLINK_CATALOG_BYTES;
        evlink_rc result = frame_catalog(bytes, &lowest);
        if (result == EVLINK_OK && system != NULL) result = check_listed(pass, system, bytes);
        if (result != EVLINK_OK) return result;
    }
    return EVLINK_OK;
}
