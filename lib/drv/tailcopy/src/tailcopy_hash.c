#include <string.h>

#include "lib/drv/tailcopy/src/tailcopy_internal.h"
#include "lib/fmt/sha256/sha256.h"
#include "mbedtls/sha256.h"

enum { TAILCOPY_NOT_224 = 0 };

_Static_assert(sizeof(mbedtls_sha256_context) <= TAILCOPY_HASH_STATE, "sha256 context fits tailcopy_hash");

void tailcopy_hash_begin(tailcopy_hash *hash) {
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    (void)mbedtls_sha256_starts(&ctx, TAILCOPY_NOT_224);
    memcpy(hash->state, &ctx, sizeof ctx);
}

static bool tailcopy_hash_add(tailcopy_hash *hash, const unsigned char *bytes, uint32_t count) {
    mbedtls_sha256_context ctx;
    int ans;
    memcpy(&ctx, hash->state, sizeof ctx);
    ans = mbedtls_sha256_update(&ctx, bytes, count);
    memcpy(hash->state, &ctx, sizeof ctx);
    return ans == 0;
}

static bool tailcopy_hash_end(const tailcopy_hash *hash, unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    mbedtls_sha256_context ctx;
    memcpy(&ctx, hash->state, sizeof ctx);
    return mbedtls_sha256_finish(&ctx, digest) == 0;
}

void tailcopy_hash_empty(unsigned char digest[LISTFRAME_DIGEST_BYTES]) { sha256_must("", 0, digest); }
void tailcopy_hash_drop_file(tailcopy *copy, uint32_t index) { if (copy->own_hash.runs && copy->own_hash.index == index) copy->own_hash.runs = false; }
void tailcopy_hash_drop_copy(tailcopy *copy, uint32_t index) { if (copy->copy_hash.runs && copy->copy_hash.index == index) copy->copy_hash.runs = false; }

static int64_t tailcopy_hash_read(tailcopy *copy, tailcopy_hash *hash, const tailcopy_spot *spot, uint64_t budget) {
    uint64_t limit = (hash->until - hash->place) < budget ? (hash->until - hash->place) : budget;
    uint32_t ask = limit < TAILCOPY_WORK_BYTES ? (limit & UINT32_MAX) : TAILCOPY_WORK_BYTES;
    tailcopy_piece piece = {.place = hash->place, .bytes = copy->work, .count = ask};
    int64_t got = copy->config.sys->read(copy->config.sys_context, spot, &piece);
    if (got <= 0 || got > ask || !tailcopy_hash_add(hash, copy->work, got & UINT32_MAX)) return -1;
    hash->place += got & UINT32_MAX;
    return got;
}

int32_t tailcopy_hash_step(tailcopy *copy, tailcopy_hash *hash, const tailcopy_spot *spot, unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    uint64_t budget = TAILCOPY_HASH_TURN;
    while (hash->place < hash->until && budget > 0u) {
        int64_t got = tailcopy_hash_read(copy, hash, spot, budget);
        if (got <= 0) {
            hash->runs = false;
            return -1;
        }
        budget -= got & UINT32_MAX;
    }
    if (hash->place < hash->until) return 0;
    hash->runs = false;
    return tailcopy_hash_end(hash, digest) ? 1 : -1;
}
