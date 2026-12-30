#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

static bool hookserve_parse_head(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    hooks_head_rc_t result = hooks_head_check(&driver->config.hooks, slot->head, slot->head_len, &slot->request);
    if (result == HOOKS_HEAD_NEED_MORE) return false;
    if (result == HOOKS_HEAD_REFUSED) {
        hookserve_refuse_with(driver, index, slot->request.status, HOOKS_PRODUCT_NONE);
        return true;
    }
    if (slot->request.route == HOOKS_ROUTE_DELIVERY_PAGE || slot->request.route == HOOKS_ROUTE_DELIVERY_INSTAGRAM) {
        slot->product = hookserve_product_byte(slot->request.product);
        hookserve_begin_body(driver, index);
        return true;
    }
    slot->product = hookserve_product_byte(slot->request.product);
    hookserve_check_handshake(driver, index);
    return true;
}

void hookserve_read_head(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    while (slot->phase == HOOKSERVE_PHASE_HEAD) {
        size_t got = 0;
        size_t room = sizeof slot->head - slot->head_len;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head + slot->head_len, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            hookserve_close(driver, index);
            return;
        }
        slot->head_len += got;
        if (hookserve_parse_head(driver, index)) return;
    }
}

void hookserve_begin_body(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    if (slot->request.head_bytes > slot->head_len || slot->request.body_bytes > HOOKS_BODY_BYTES_MAX) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_BAD_REQUEST, slot->product);
        return;
    }
    size_t early = slot->head_len - slot->request.head_bytes;
    size_t wanted = slot->request.body_bytes;
    size_t copy = early < wanted ? early : wanted;
    if (copy > 0) memcpy(slot->body, slot->head + slot->request.head_bytes, copy);
    slot->received = copy;
    slot->phase = HOOKSERVE_PHASE_BODY;
    slot->deadline_ms = hookserve_later(hookserve_now(driver), HOOKSERVE_BODY_MS);
    if (slot->received == wanted) {
        hookserve_check_body(driver, index);
    } else {
        hookserve_read_body(driver, index);
    }
}

void hookserve_read_body(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    while (slot->phase == HOOKSERVE_PHASE_BODY && slot->received < slot->request.body_bytes) {
        size_t got = 0;
        size_t room = slot->request.body_bytes - slot->received;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->body + slot->received, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            hookserve_close(driver, index);
            return;
        }
        slot->received += got;
    }
    if (slot->phase == HOOKSERVE_PHASE_BODY) hookserve_check_body(driver, index);
}
