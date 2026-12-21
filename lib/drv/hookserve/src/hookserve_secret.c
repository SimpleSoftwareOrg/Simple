#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

static core_str_t hookserve_secret_name(const hookserve_config *config, uint8_t product) {
    if (product == HOOKS_PRODUCT_PAGE) return config->page_secret_name;
    if (product == HOOKS_PRODUCT_INSTAGRAM) return config->instagram_secret_name;
    return (core_str_t){NULL, 0};
}

static core_str_t hookserve_token_name(const hookserve_config *config, uint8_t product) {
    if (product == HOOKS_PRODUCT_PAGE) return config->page_token_name;
    if (product == HOOKS_PRODUCT_INSTAGRAM) return config->instagram_token_name;
    return (core_str_t){NULL, 0};
}

static void hookserve_wipe_key(hookserve *driver) {
    volatile unsigned char *bytes = driver->key_bytes;
    for (size_t index = 0; index < sizeof driver->key_bytes; index++) bytes[index] = 0;
}

static bool hookserve_copy_key(hookserve *driver, core_str_t name, size_t *length) {
    core_str_t value;
    hookserve_wipe_key(driver);
    if (name.ptr == NULL || name.len == 0) return false;
    value = secrets_local(driver->config.secret_store, name);
    if (value.ptr == NULL || value.len == 0 || value.len > sizeof driver->key_bytes) return false;
    memcpy(driver->key_bytes, value.ptr, value.len);
    *length = value.len;
    return true;
}

static hooks_body_decision_t hookserve_decide_body(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    core_str_t name = hookserve_secret_name(&driver->config, slot->product);
    hooks_body_decision_t decision = {HOOKS_BODY_REFUSED_SIGNATURE, HOOKS_PRODUCT_NONE};
    size_t length = 0;
    hooks_bytes_t body = {slot->body, slot->received};
    hooks_bytes_t secret;
    if (!hookserve_copy_key(driver, name, &length)) return decision;
    secret = (hooks_bytes_t){driver->key_bytes, length};
    decision = hooks_body_decide(&slot->request, body, secret);
    hookserve_wipe_key(driver);
    return decision;
}

void hookserve_check_body(hookserve *driver, uint32_t index) {
    uint8_t product = driver->slots[index].product;
    hooks_body_decision_t decision = hookserve_decide_body(driver, index);
    if (decision.result != HOOKS_BODY_STORE || hookserve_product_byte(decision.product) != product) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_FORBIDDEN, product);
        return;
    }
    hookserve_store_body(driver, index, hookserve_product_byte(decision.product));
}

static hooks_handshake_rc_t hookserve_decide_handshake(hookserve *driver, uint32_t index, size_t *length) {
    hookserve_slot_t *slot = &driver->slots[index];
    core_str_t name = hookserve_token_name(&driver->config, slot->product);
    hooks_challenge_t challenge = {slot->challenge, HOOKS_CHALLENGE_BYTES_MAX, 0};
    hooks_bytes_t token;
    size_t key_length = 0;
    hooks_handshake_rc_t result;
    if (!hookserve_copy_key(driver, name, &key_length)) return HOOKS_HANDSHAKE_REFUSED;
    token = (hooks_bytes_t){driver->key_bytes, key_length};
    result = hooks_handshake_decide(slot->request.query, token, &challenge);
    hookserve_wipe_key(driver);
    *length = challenge.length;
    return result;
}

void hookserve_check_handshake(hookserve *driver, uint32_t index) {
    uint8_t product = driver->slots[index].product;
    size_t length = 0;
    hooks_handshake_rc_t result = hookserve_decide_handshake(driver, index, &length);
    if (result != HOOKS_HANDSHAKE_CHALLENGE) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_FORBIDDEN, product);
        return;
    }
    hookserve_answer_challenge(driver, index, length);
    hookserve_note_result(driver, product, HOOKS_RESULT_HANDSHAKE);
}
