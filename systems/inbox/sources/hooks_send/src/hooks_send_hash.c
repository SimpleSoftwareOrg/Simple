#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

static const char hooks_send_far_prefix[] = "fb:sent:";

bool hooks_send_far_id_hash(core_str_t reply_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char preimage[16 + HOOKS_SEND_ID_MAX_BYTES];
    size_t prefix_len = sizeof hooks_send_far_prefix - 1U;
    if (out_hash == NULL || reply_id.ptr == NULL || reply_id.len == 0U ||
        reply_id.len > HOOKS_SEND_ID_MAX_BYTES) {
        return false;
    }
    memcpy(preimage, hooks_send_far_prefix, prefix_len);
    memcpy(preimage + prefix_len, reply_id.ptr, reply_id.len);
    return sha256_of(preimage, prefix_len + reply_id.len, out_hash);
}
