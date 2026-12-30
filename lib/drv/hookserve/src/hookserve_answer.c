#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

uint8_t hookserve_product_byte(hooks_product_t product) {
    if (product == HOOKS_PRODUCT_PAGE) return HOOKS_RECEIVED_PRODUCT_PAGE;
    if (product == HOOKS_PRODUCT_INSTAGRAM) return HOOKS_RECEIVED_PRODUCT_INSTAGRAM;
    return 0u;
}

static const unsigned char HOOKSERVE_LIMITED_ANSWER[] =
    "HTTP/1.1 429 Too Many Requests\r\nContent-Type: text/plain; charset=utf-8\r\n"
    "Content-Length: 18\r\nRetry-After: 2\r\nConnection: close\r\n\r\nToo Many Requests\n";

static void hookserve_bump(uint64_t *value) {
    if (*value != UINT64_MAX) *value = *value + 1;
}

static hookserve_tally_t *hookserve_tally(hookserve *driver, uint8_t product) {
    if (product < HOOKS_PRODUCT_PAGE || product > HOOKS_PRODUCT_INSTAGRAM) return NULL;
    return &driver->counters.product[product - 1u];
}

static void hookserve_note_accept(hookserve_tally_t *tally, hooks_result_t result) {
    if (result == HOOKS_RESULT_ACCEPTED) hookserve_bump(&tally->accepted);
    if (result == HOOKS_RESULT_HANDSHAKE) hookserve_bump(&tally->handshake);
    if (result == HOOKS_RESULT_NOT_FOUND) hookserve_bump(&tally->not_found);
    if (result == HOOKS_RESULT_FORBIDDEN) hookserve_bump(&tally->forbidden);
    if (result == HOOKS_RESULT_TOO_LARGE) hookserve_bump(&tally->too_large);
}

void hookserve_note_result(hookserve *driver, uint8_t product, hooks_result_t result) {
    hookserve_tally_t *tally;
    hooks_counters_note(&driver->counters.hooks, result);
    tally = hookserve_tally(driver, product);
    if (tally != NULL) hookserve_note_accept(tally, result);
}

void hookserve_note_limited(hookserve *driver, uint8_t product) {
    hookserve_tally_t *tally = hookserve_tally(driver, product);
    if (tally != NULL) hookserve_bump(&tally->limited);
}

void hookserve_note_timeout(hookserve *driver, uint8_t product) {
    hookserve_tally_t *tally = hookserve_tally(driver, product);
    if (tally == NULL) {
        hookserve_bump(&driver->counters.timeout_unrouted);
    } else {
        hookserve_bump(&tally->timeout);
    }
}

static hooks_result_t hookserve_result_for_status(uint16_t status) {
    if (status == HOOKS_STATUS_BAD_REQUEST) return HOOKS_RESULT_BAD_REQUEST;
    if (status == HOOKS_STATUS_FORBIDDEN) return HOOKS_RESULT_FORBIDDEN;
    if (status == HOOKS_STATUS_NOT_FOUND) return HOOKS_RESULT_NOT_FOUND;
    if (status == HOOKS_STATUS_TOO_LARGE) return HOOKS_RESULT_TOO_LARGE;
    return HOOKS_RESULT_INTERNAL;
}

static void hookserve_begin_send(hookserve *driver, uint32_t index, size_t length) {
    hookserve_slot_t *slot = &driver->slots[index];
    uint64_t now = hookserve_now(driver);
    slot->phase = HOOKSERVE_PHASE_SENDING;
    slot->blocked = false;
    slot->answer_len = length;
    slot->answer_sent = 0;
    slot->deadline_ms = hookserve_later(now, HOOKSERVE_SEND_MS);
    slot->until_ms = hookserve_later(now, HOOKSERVE_REQUEST_MS);
}

static void hookserve_write_answer(hookserve *driver, uint32_t index, const hooks_answer_t *answer) {
    hookserve_slot_t *slot = &driver->slots[index];
    size_t length = hooks_answer_write(answer, slot->answer, sizeof slot->answer);
    if (length == 0) {
        hookserve_close(driver, index);
        return;
    }
    hookserve_begin_send(driver, index, length);
}

void hookserve_refuse_with(hookserve *driver, uint32_t index, uint16_t status, uint8_t product) {
    hooks_answer_t answer = {HOOKS_ANSWER_REFUSAL, status, {NULL, 0}};
    hookserve_note_result(driver, product, hookserve_result_for_status(status));
    hookserve_write_answer(driver, index, &answer);
}

void hookserve_refuse_limited(hookserve *driver, uint32_t index, uint8_t product) {
    hookserve_slot_t *slot = &driver->slots[index];
    size_t length = sizeof HOOKSERVE_LIMITED_ANSWER - 1u;
    hookserve_note_limited(driver, product);
    if (length > sizeof slot->answer) {
        hookserve_close(driver, index);
        return;
    }
    memcpy(slot->answer, HOOKSERVE_LIMITED_ANSWER, length);
    hookserve_begin_send(driver, index, length);
}

void hookserve_answer_stored(hookserve *driver, uint32_t index) {
    hooks_answer_t answer = {HOOKS_ANSWER_STORED, HOOKS_STATUS_OK, {NULL, 0}};
    hookserve_write_answer(driver, index, &answer);
}

void hookserve_answer_challenge(hookserve *driver, uint32_t index, size_t length) {
    hookserve_slot_t *slot = &driver->slots[index];
    hooks_answer_t answer = {HOOKS_ANSWER_CHALLENGE, HOOKS_STATUS_OK, {slot->challenge, length}};
    hookserve_write_answer(driver, index, &answer);
}

static bool hookserve_send_step(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    size_t taken = 0;
    size_t left = slot->answer_len - slot->answer_sent;
    plis_rc_t result = plis_send(driver->config.listener, index, (plis_bytes_t){slot->answer + slot->answer_sent, left}, &taken);
    if (result == PLIS_AGAIN) {
        slot->blocked = true;
        return false;
    }
    if (result != PLIS_OK || taken == 0 || taken > left) {
        hookserve_close(driver, index);
        return false;
    }
    slot->answer_sent += taken;
    slot->deadline_ms = hookserve_later(hookserve_now(driver), HOOKSERVE_SEND_MS);
    return true;
}

void hookserve_send(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    slot->blocked = false;
    while (slot->phase == HOOKSERVE_PHASE_SENDING && slot->answer_sent < slot->answer_len) {
        if (!hookserve_send_step(driver, index)) return;
    }
    if (slot->phase == HOOKSERVE_PHASE_SENDING) hookserve_close(driver, index);
}
