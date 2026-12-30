#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/https/src/https_internal.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(HTTPS_DIGEST_BYTES == SHA256_BYTES, "a used key is remembered by its digest");

void https_used_wipe(https *driver) {
    https_wipe(driver->used, sizeof driver->used);
    driver->used_count = 0;
}

static bool is_used(const https *driver, const https_digest *digest) {
    for (uint8_t index = 0; index < driver->used_count && index < HTTPS_USED_KEYS; index++) {
        if (memcmp(driver->used[index].bytes, digest->bytes, HTTPS_DIGEST_BYTES) == 0) return true;
    }
    return driver->used_count > HTTPS_USED_KEYS;
}

static void keep_used(https *driver, const https_digest *digest) {
    if (is_used(driver, digest)) return;
    if (driver->used_count < HTTPS_USED_KEYS) driver->used[driver->used_count] = *digest;
    driver->used_count++;
}

void https_used_add(https *driver, core_str_t value) {
    https_digest digest;
    if (sha256_of(value.ptr, value.len, digest.bytes)) keep_used(driver, &digest);
    else driver->used_count = HTTPS_USED_KEYS + 1u;
    https_wipe(&digest, sizeof digest);
}

static bool holds_used(const https *driver, const cred_captured *captured) {
    https_digest digest;
    bool used = false;
    for (uint8_t index = 0; index < captured->count && index < CRED_RULES && !used; index++) {
        used = !sha256_of(captured->values[index].ptr, captured->values[index].len, digest.bytes) || is_used(driver, &digest);
    }
    https_wipe(&digest, sizeof digest);
    return used;
}

static uint32_t keep_captured(https_call *call, const cred_captured *captured) {
    secrets *store = call->driver->config.secrets;
    secrets_rc taken = SECRETS_OK;
    if (holds_used(call->driver, captured)) {
        https_line_own_key(call->driver, call->request.host);
        return 0;
    }
    for (uint8_t index = 0; index < captured->count && index < CRED_RULES && taken == SECRETS_OK; index++) {
        taken = secrets_take(store, captured->names[index], call->request.host, captured->values[index]);
    }
    if (taken == SECRETS_OK) return captured->count;
    https_line_take(call->driver, call->request.host, taken);
    return 0;
}

typedef struct https_kept {
    uint64_t plain_number[OUTCALL_PLAIN_MAX];
    uint32_t captured;
    uint32_t tail;
    uint16_t plain_bytes[OUTCALL_PLAIN_MAX];
    uint8_t plain_state[OUTCALL_PLAIN_MAX];
    uint8_t plain_count;
} https_kept;

static uint32_t put_plain(https_kept *kept, const cred_captured *captured, unsigned char *tail) {
    uint32_t used = 0;
    kept->plain_count = captured->plain_count;
    for (uint8_t index = 0; index < captured->plain_count && index < OUTCALL_PLAIN_MAX; index++) {
        core_str_t text = captured->plain_text[index];
        kept->plain_state[index] = captured->plain_state[index];
        kept->plain_number[index] = captured->plain_number[index];
        if (text.ptr == NULL || text.len == 0 || text.len > OUTCALL_PLAIN_TEXT_MAX) continue;
        kept->plain_bytes[index] = core_at_most_u16(text.len, OUTCALL_PLAIN_TEXT_MAX);
        memcpy(tail + used, text.ptr, kept->plain_bytes[index]);
        used += kept->plain_bytes[index];
    }
    return used;
}

static void keep_plain(https_call *call, const cred_captured *captured, cred_rc verdict, https_kept *kept) {
    https *driver = call->driver;
    memset(kept, 0, sizeof *kept);
    if (verdict != CRED_OK) https_line_capture(driver, call->request.host, verdict);
    kept->captured = verdict == CRED_OK ? keep_captured(call, captured) : 0u;
    kept->tail = put_plain(kept, captured, driver->work + sizeof(outcall_answered));
}

static bool kept_from_body(https_call *call, size_t body_len, https_kept *kept) {
    cred_captured captured;
    core_str_t body = {.ptr = (const char *)call->driver->answer, .len = body_len};
    cred_rc verdict = cred_capture(call->request.capture, body, &captured);
    bool refused = https_plain_finds(call->driver, &captured);
    if (!refused) keep_plain(call, &captured, verdict, kept);
    https_wipe(&captured, sizeof captured);
    return !refused;
}

static void push_kept(https_call *call, const https_kept *kept) {
    https *driver = call->driver;
    outcall_answered fixed;
    uint16_t *const places[OUTCALL_PLAIN_MAX] = {&fixed.plain_bytes_1, &fixed.plain_bytes_2, &fixed.plain_bytes_3, &fixed.plain_bytes_4};
    https_answered(call, HTTPS_ANSWERED, &fixed);
    fixed.captured = kept->captured;
    fixed.plain_count = kept->plain_count;
    memcpy(fixed.plain_state, kept->plain_state, sizeof fixed.plain_state);
    memcpy(fixed.plain_number, kept->plain_number, sizeof fixed.plain_number);
    for (size_t index = 0; index < OUTCALL_PLAIN_MAX; index++) *places[index] = kept->plain_bytes[index];
    memcpy(driver->work, &fixed, sizeof fixed);
    (void)https_push_call(call, driver->work, OUTCALL_ANSWERED_BYTES + kept->tail);
    https_wipe(driver->work, sizeof fixed + kept->tail);
}

void https_answer_captured(https_call *call, size_t body_len) {
    https_kept kept;
    if (kept_from_body(call, body_len, &kept)) push_kept(call, &kept);
    else https_refuse(call, body_len);
}
