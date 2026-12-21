#include <string.h>

#include "systems/desk/work/verify_client/verify_client.h"

bool verify_client_checks_loaded(const verify_client_state *state,
                                 uint8_t out_playbook_hash[WORK_HASH_BYTES]) {
    if (out_playbook_hash != NULL) memset(out_playbook_hash, 0, WORK_HASH_BYTES);
    if (state == NULL || out_playbook_hash == NULL || state->checks.valid == 0u) return false;
    memcpy(out_playbook_hash, state->checks.playbook_hash, WORK_HASH_BYTES);
    return true;
}
