#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { COMPOSE_LABEL_BYTES = 8 };

static const uint8_t COMPOSE_LABEL[COMPOSE_LABEL_BYTES] = {'C', 'O', 'M', 'P', 'O', 'S', 'E', 1};

bool posting_compose_event_id(uint8_t brand, core_str_t key, uint8_t out[EDITORIAL_ID_BYTES]) {
    uint8_t named[COMPOSE_LABEL_BYTES + 1 + POSTING_COMPOSE_KEY_MAX];
    uint8_t digest[SHA256_BYTES];
    if (out == NULL || key.ptr == NULL || key.len == 0 || key.len > POSTING_COMPOSE_KEY_MAX) return false;
    memcpy(named, COMPOSE_LABEL, COMPOSE_LABEL_BYTES);
    named[COMPOSE_LABEL_BYTES] = brand;
    memcpy(named + COMPOSE_LABEL_BYTES + 1, key.ptr, key.len);
    if (!sha256_of(named, COMPOSE_LABEL_BYTES + 1u + key.len, digest)) return false;
    memcpy(out, digest, EDITORIAL_ID_BYTES);
    posting_approval_mark_no_event(out);
    return true;
}
