#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

static const uint8_t JOB_KEY_PREFIX[8] = {'d', 'e', 's', 'k', '-', 'j', 'o', 'b'};

static const char *const REASON_TEXTS[] = {
    "",
    "desk open jobs list is full",
    "caller identity is not authorized for desk jobs",
    "publication channel mode is not desk worker",
    "channel is outside 1 to 16",
    "no playbook is configured for channel",
    "desk job was not found",
    "desk job is already claimed",
    "caller does not hold the lease for this job",
    "lease sequence does not match active claim",
    "job lease has expired",
    "field value is invalid",
    "job state does not allow this operation",
};

static const char *const STOP_REASON_TEXTS[] = {
    "",
    "stop_playbook",
    "stop_locked",
    "stop_precond",
    "stop_signin",
    "stop_blocker",
    "stop_control",
    "stop_screen",
    "stop_preview",
    "stop_gate",
    "stop_model_bad_reply",
    "stop_io",
};

static uint8_t low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

void desk_jobs_init(desk_jobs_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
    state->lease_minutes = DESK_LEASE_MINUTES_DEFAULT;
}

bool desk_jobs_set_identity(desk_jobs_state *state, uint32_t desk_identity) {
    if (state == NULL || desk_identity == 0) return false;
    state->desk_identity = desk_identity;
    return true;
}

bool desk_jobs_set_lease_minutes(desk_jobs_state *state, uint32_t minutes) {
    if (state == NULL || minutes < DESK_LEASE_MINUTES_MIN || minutes > DESK_LEASE_MINUTES_MAX) return false;
    state->lease_minutes = minutes;
    return true;
}

bool desk_all_zero(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

static bool name_char_valid(unsigned char byte, bool first) {
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    if (first) return lower;
    return lower || digit || byte == '_';
}

bool desk_playbook_name_valid(const char *name, uint8_t name_bytes) {
    if (name == NULL || name_bytes == 0 || name_bytes > ASSIST_PLAYBOOK_NAME_MAX) return false;
    for (uint8_t index = 0; index < name_bytes; index++) {
        unsigned char byte;
        memcpy(&byte, &name[index], 1);
        if (!name_char_valid(byte, index == 0)) return false;
    }
    return true;
}

bool desk_url_valid(const char *url, uint16_t url_bytes) {
    if (url_bytes == 0) return true;
    if (url == NULL || url_bytes > ASSIST_URL_MAX) return false;
    for (uint16_t index = 0; index < url_bytes; index++) {
        unsigned char byte;
        memcpy(&byte, &url[index], 1);
        if (byte < 0x20u || byte == 0x7Fu) return false;
    }
    return true;
}

bool desk_caller_allowed(const desk_jobs_state *state, uint32_t caller_id) {
    if (state == NULL || state->desk_identity == 0) return false;
    return caller_id == state->desk_identity;
}

bool desk_jobs_pub_key(const uint8_t post_id[ASSIST_ID_BYTES], uint32_t revision, uint8_t channel,
                       uint8_t out_key[ASSIST_ID_BYTES]) {
    uint8_t input[DESK_PUB_KEY_INPUT_BYTES];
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

bool desk_jobs_job_key(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t out_key[ASSIST_ID_BYTES]) {
    uint8_t input[DESK_JOB_KEY_INPUT_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (pub_id == NULL || out_key == NULL || desk_all_zero(pub_id, ASSIST_ID_BYTES)) return false;
    memcpy(input, JOB_KEY_PREFIX, sizeof JOB_KEY_PREFIX);
    memcpy(input + sizeof JOB_KEY_PREFIX, pub_id, ASSIST_ID_BYTES);
    if (!sha256_of(input, sizeof input, digest)) return false;
    memcpy(out_key, digest, ASSIST_ID_BYTES);
    return true;
}

const char *desk_jobs_reason_text(uint8_t reason) {
    size_t count = sizeof REASON_TEXTS / sizeof REASON_TEXTS[0];
    if (reason >= count) return "unknown desk job refusal";
    return REASON_TEXTS[reason];
}

const char *desk_jobs_stop_reason_text(uint8_t stop_reason) {
    size_t count = sizeof STOP_REASON_TEXTS / sizeof STOP_REASON_TEXTS[0];
    if (stop_reason >= count) return "stop_unknown";
    return STOP_REASON_TEXTS[stop_reason];
}

const char *desk_jobs_text_selector(void) {
    return "posts_text_of";
}

uint8_t desk_wait_reason_of_stop(uint8_t stop_reason) {
    if (stop_reason == ASSIST_STOP_SIGNIN) return EDITORIAL_WAIT_AUTH_FAILED;
    if (stop_reason == ASSIST_STOP_BLOCKER) return EDITORIAL_WAIT_CHALLENGE;
    return EDITORIAL_WAIT_UNKNOWN;
}

void desk_clear_outcome(desk_jobs_outcome *outcome) {
    if (outcome != NULL) memset(outcome, 0, sizeof *outcome);
}

bool desk_emit_reject(desk_jobs_outcome *outcome, const uint8_t subject[ASSIST_ID_BYTES], uint8_t reason) {
    assist_rejected rejected;
    if (outcome == NULL) return false;
    desk_clear_outcome(outcome);
    memset(&rejected, 0, sizeof rejected);
    if (subject != NULL) memcpy(rejected.subject, subject, ASSIST_ID_BYTES);
    rejected.reason = reason;
    outcome->status = DESK_OUTCOME_REJECTED;
    outcome->reason = reason;
    outcome->emit_count = 1;
    outcome->emits[0].kind = ASSIST_REJECTED;
    outcome->emits[0].len = sizeof rejected;
    memcpy(outcome->emits[0].payload, &rejected, sizeof rejected);
    return false;
}

bool desk_emit_fixed(desk_jobs_outcome *outcome, uint16_t kind, const void *value, uint32_t bytes) {
    uint8_t slot;
    if (outcome == NULL || value == NULL || bytes > DESK_EMIT_PAYLOAD_MAX) return false;
    slot = outcome->emit_count;
    if (slot >= DESK_EMIT_MAX) return false;
    outcome->emits[slot].kind = kind;
    outcome->emits[slot].reserved = 0;
    outcome->emits[slot].len = bytes;
    memcpy(outcome->emits[slot].payload, value, bytes);
    outcome->emit_count += 1;
    return true;
}

uint16_t desk_u16_of_size(size_t value) {
    uint16_t narrowed = 0;
    if (value <= UINT16_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

uint32_t desk_u32_of_size(size_t value) {
    uint32_t narrowed = 0;
    if (value <= UINT32_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}
