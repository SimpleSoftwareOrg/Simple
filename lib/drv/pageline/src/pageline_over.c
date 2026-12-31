#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageline/src/pageline_internal.h"

static bool pageline_is_fresh(const pageline *driver, uint32_t index) {
    const pageline_slot *slot = &driver->slots[index];
    if (slot->phase == PAGELINE_WAIT_HEAD) return true;
    return slot->phase == PAGELINE_HEAD && driver->head_owner == index && driver->head_len == 0;
}

static bool pageline_is_established(const pageline_slot *slot) {
    return slot->phase == PAGELINE_WAIT_GREETING || slot->phase == PAGELINE_OPEN;
}

drv_open pageline_still_open(const pageline *driver) {
    drv_open open = {.fresh = 0, .answered = 0};
    for (uint32_t index = 0; driver != NULL && index < PAGELINE_LINES; index++) {
        if (pageline_is_fresh(driver, index)) {
            open.fresh |= 1u << index;
        } else if (pageline_is_established(&driver->slots[index])) {
            open.answered |= 1u << index;
        }
    }
    return open;
}

static void pageline_rebind_slot(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    if (!pageline_is_established(slot)) return;
    slot->reader.message_buf = slot->in_buf;
    slot->rights_due_ms = 0;
    if (slot->record.order > driver->next_order) driver->next_order = slot->record.order;
}

static void pageline_adopt_slot(pageline *driver, uint32_t index, bool fresh, uint64_t now_ms) {
    pageline_slot *slot = &driver->slots[index];
    if (fresh) {
        slot->phase = PAGELINE_WAIT_HEAD;
        slot->head_deadline_ms = pageline_later(now_ms, PAGELINE_HEAD_MS);
        return;
    }
    slot->ctrl_len = pageline_write_close_frame(WSFRAME_CLOSE_GOING_AWAY, slot->ctrl_buf, sizeof slot->ctrl_buf);
    slot->ctrl_sent = 0;
    slot->ctrl_blocked = false;
    slot->close_code = WSFRAME_CLOSE_GOING_AWAY;
    slot->phase = PAGELINE_CLOSING;
    slot->send_stall_ms = pageline_later(now_ms, PAGELINE_STALL_MS);
}

void pageline_take_over(pageline *driver, drv_open left) {
    uint64_t now_ms;
    if (driver == NULL || driver->config.host == NULL) return;
    if (driver->starts == 0) driver->starts = evhost_starts(driver->config.host);
    now_ms = pageline_now(driver);
    driver->listening = true;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        const uint32_t bit = 1u << index;
        if (((left.fresh | left.answered) & bit) == 0) continue;
        if (driver->slots[index].phase != PAGELINE_FREE) {
            pageline_rebind_slot(driver, index);
        } else {
            pageline_adopt_slot(driver, index, (left.fresh & bit) != 0, now_ms);
        }
    }
}
