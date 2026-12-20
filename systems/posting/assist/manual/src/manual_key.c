#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/manual/src/manual_internal.h"

static const char MANUAL_HTTPS_PREFIX[] = "https://";
static const uint16_t MANUAL_HTTPS_LEN = 8;

static const char *const MANUAL_CLOSE_TEXTS[] = {
    "",
    "manual_cancelled",
    "manual_skipped",
    "manual_wrong_channel",
    "manual_duplicate",
    "manual_other",
};

static const char *const MANUAL_REFUSAL_TEXTS[] = {
    "",
    "manual open packs list is full",
    "caller identity is not authorized",
    "channel mode is not manual",
    "channel is outside 1 to 16",
    "no playbook is configured for channel",
    "manual pack was not found",
    "manual pack is already claimed",
    "caller does not hold this pack",
    "sequence does not match",
    "lease has expired",
    "field value is invalid",
    "pack state does not allow this operation",
};

static uint8_t low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

void manual_init(manual_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}

bool manual_all_zero(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

static bool ascii_printable_no_space(const char *url, uint16_t url_bytes) {
    for (uint16_t index = 0; index < url_bytes; index++) {
        unsigned char byte;
        memcpy(&byte, &url[index], 1);
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

static bool host_span_valid(const char *url, uint16_t url_bytes) {
    uint16_t stop = MANUAL_HTTPS_LEN;
    unsigned char first;
    while (stop < url_bytes) {
        unsigned char byte;
        memcpy(&byte, &url[stop], 1);
        if (byte == '/' || byte == '?' || byte == '#') break;
        stop += 1;
    }
    if (stop <= MANUAL_HTTPS_LEN) return false;
    memcpy(&first, &url[MANUAL_HTTPS_LEN], 1);
    return first != ':' && first != '.';
}

bool manual_url_valid(const char *url, uint16_t url_bytes) {
    if (url == NULL || url_bytes <= MANUAL_HTTPS_LEN || url_bytes > ASSIST_URL_MAX) return false;
    if (memcmp(url, MANUAL_HTTPS_PREFIX, MANUAL_HTTPS_LEN) != 0) return false;
    if (!ascii_printable_no_space(url, url_bytes)) return false;
    return host_span_valid(url, url_bytes);
}

bool manual_set_image_base(manual_state *state, const char *base_url, uint16_t base_bytes) {
    if (state == NULL || base_bytes > MANUAL_IMAGE_BASE_MAX) return false;
    if (!manual_url_valid(base_url, base_bytes)) return false;
    memset(state->image_base, 0, sizeof state->image_base);
    memcpy(state->image_base, base_url, base_bytes);
    state->image_base_bytes = base_bytes;
    return true;
}

bool manual_url_matches_base(const manual_state *state, const char *url, uint16_t url_bytes) {
    uint16_t base_len;
    if (state == NULL || url == NULL || state->image_base_bytes == 0) return false;
    base_len = state->image_base_bytes;
    if (base_len > MANUAL_IMAGE_BASE_MAX || url_bytes < base_len) return false;
    if (memcmp(url, state->image_base, base_len) != 0) return false;
    if (state->image_base[base_len - 1u] == '/') return true;
    return url_bytes > base_len && url[base_len] == '/';
}

bool manual_pub_key(const uint8_t post_id[ASSIST_ID_BYTES], uint32_t revision, uint8_t channel,
                    uint8_t out_key[ASSIST_ID_BYTES]) {
    uint8_t input[MANUAL_PUB_KEY_INPUT_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (post_id == NULL || out_key == NULL || channel == 0 || channel > ASSIST_CHANNELS_MAX) return false;
    memcpy(input, post_id, ASSIST_ID_BYTES);
    input[16] = low_byte(revision);
    input[17] = low_byte(revision >> 8);
    input[18] = low_byte(revision >> 16);
    input[19] = low_byte(revision >> 24);
    input[20] = channel;
    if (!sha256_of(input, sizeof input, digest)) return false;
    memcpy(out_key, digest, ASSIST_ID_BYTES);
    return true;
}

const char *manual_close_reason_text(uint8_t close_reason) {
    size_t count = sizeof MANUAL_CLOSE_TEXTS / sizeof MANUAL_CLOSE_TEXTS[0];
    if (close_reason >= count) return "manual_unknown";
    return MANUAL_CLOSE_TEXTS[close_reason];
}

const char *manual_refusal_text(uint8_t reason) {
    size_t count = sizeof MANUAL_REFUSAL_TEXTS / sizeof MANUAL_REFUSAL_TEXTS[0];
    if (reason >= count) return "unknown manual refusal";
    return MANUAL_REFUSAL_TEXTS[reason];
}

void manual_clear_outcome(manual_outcome *outcome) {
    if (outcome != NULL) memset(outcome, 0, sizeof *outcome);
}

bool manual_emit_reject(manual_outcome *outcome, const uint8_t subject[ASSIST_ID_BYTES], uint8_t reason) {
    assist_rejected rejected;
    if (outcome == NULL) return false;
    manual_clear_outcome(outcome);
    memset(&rejected, 0, sizeof rejected);
    if (subject != NULL) memcpy(rejected.subject, subject, ASSIST_ID_BYTES);
    rejected.reason = reason;
    outcome->status = MANUAL_OUTCOME_REJECTED;
    outcome->reason = reason;
    outcome->emit_count = 1;
    outcome->emits[0].kind = ASSIST_REJECTED;
    outcome->emits[0].len = sizeof rejected;
    memcpy(outcome->emits[0].payload, &rejected, sizeof rejected);
    return false;
}

bool manual_emit_fixed(manual_outcome *outcome, uint16_t kind, const void *value, uint32_t bytes) {
    uint8_t slot;
    if (outcome == NULL || value == NULL || bytes > MANUAL_EMIT_PAYLOAD_MAX) return false;
    slot = outcome->emit_count;
    if (slot >= MANUAL_EMIT_MAX) return false;
    outcome->emits[slot].kind = kind;
    outcome->emits[slot].reserved = 0;
    outcome->emits[slot].len = bytes;
    memcpy(outcome->emits[slot].payload, value, bytes);
    outcome->emit_count += 1;
    return true;
}

bool manual_emit_tailed(manual_outcome *outcome, uint16_t kind, ev_bytes fixed, ev_bytes tail) {
    uint8_t slot;
    if (outcome == NULL || fixed.bytes == NULL || tail.len > MANUAL_EMIT_PAYLOAD_MAX) return false;
    if (fixed.len > MANUAL_EMIT_PAYLOAD_MAX - tail.len) return false;
    slot = outcome->emit_count;
    if (slot >= MANUAL_EMIT_MAX) return false;
    outcome->emits[slot].kind = kind;
    outcome->emits[slot].reserved = 0;
    outcome->emits[slot].len = fixed.len + tail.len;
    memcpy(outcome->emits[slot].payload, fixed.bytes, fixed.len);
    if (tail.len > 0 && tail.bytes != NULL) memcpy(outcome->emits[slot].payload + fixed.len, tail.bytes, tail.len);
    outcome->emit_count += 1;
    return true;
}

uint8_t manual_u8_of_u32(uint32_t value) {
    uint8_t narrowed = 0;
    if (value <= UINT8_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

uint16_t manual_u16_of_size(size_t value) {
    uint16_t narrowed = 0;
    if (value <= UINT16_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

uint32_t manual_u32_of_size(size_t value) {
    uint32_t narrowed = 0;
    if (value <= UINT32_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}
