#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hooks/src/hooks_internal.h"
#include "lib/fmt/hooksig/hooksig.h"

static bool hooks_handshake_arguments_ok(hooks_bytes_t query, hooks_bytes_t verify_token,
                                          const hooks_challenge_t *out) {
    if (out == NULL) return false;
    if (!hooks_bytes_valid(query)) return false;
    if (!hooks_bytes_valid(verify_token)) return false;
    if (out->bytes == NULL && out->capacity > 0) return false;
    return true;
}

hooks_handshake_rc_t hooks_handshake_decide(hooks_bytes_t query, hooks_bytes_t verify_token, hooks_challenge_t *out) {
    hooksig_out_t hooksig_out;
    hooksig_bytes_t hooksig_query;
    hooksig_bytes_t token;
    hooksig_rc_t status;
    if (!hooks_handshake_arguments_ok(query, verify_token, out)) {
        if (out != NULL) out->length = 0;
        return HOOKS_HANDSHAKE_REFUSED;
    }
    out->length = 0;
    hooksig_out = (hooksig_out_t){out->bytes, out->capacity, 0};
    hooksig_query = (hooksig_bytes_t){query.bytes, query.length};
    token = (hooksig_bytes_t){verify_token.bytes, verify_token.length};
    status = hooksig_challenge(hooksig_query, token, &hooksig_out);
    if (status != HOOKSIG_ANSWER) return HOOKS_HANDSHAKE_REFUSED;
    out->length = hooksig_out.length;
    return HOOKS_HANDSHAKE_CHALLENGE;
}
