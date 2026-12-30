#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

bool mserve_body_early(mserve_slot *slot) {
    size_t early = slot->head_len - slot->request.head_bytes;
    if (slot->request.body_bytes == 0) return true;
    if (early > slot->request.body_bytes) return false;
    memcpy(slot->window.bytes, slot->head + slot->request.head_bytes, early);
    slot->received = early;
    return true;
}

void mserve_body_begin(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    uint64_t now = mserve_now(driver);
    slot->phase = MSERVE_RECEIVING;
    slot->deadline_ms = mserve_later(now, MSERVE_STALL_MS);
    slot->until_ms = mserve_later(now, MSERVE_RECEIVE_MS);
    mserve_body_read(driver, index);
}

void mserve_body_read(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    while (slot->received < slot->request.body_bytes) {
        size_t got = 0;
        size_t room = slot->request.body_bytes - slot->received;
        plis_rc_t heard = plis_recv(driver->config.listener, index, (plis_room_t){slot->window.bytes + slot->received, room}, &got);
        if (heard == PLIS_AGAIN) return;
        if (heard != PLIS_OK || got == 0 || got > room) {
            mserve_close(driver, index);
            return;
        }
        slot->received += got;
        slot->deadline_ms = mserve_later(mserve_now(driver), MSERVE_STALL_MS);
    }
    mserve_upload_received(driver, index);
}
