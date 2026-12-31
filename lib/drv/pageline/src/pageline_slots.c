#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageline/src/pageline_internal.h"

enum { PAGELINE_VISIBLE_LOW = 0x21, PAGELINE_VISIBLE_HIGH = 0x7E };

static const char PAGELINE_SCHEME[] = "https://";

void pageline_wipe(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) cursor[index] = 0;
}

uint64_t pageline_now(const pageline *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

uint64_t pageline_later(uint64_t moment, uint64_t span) {
    return moment > UINT64_MAX - span ? UINT64_MAX : moment + span;
}

bool pageline_wall(const pageline *driver, int64_t *seconds) {
    ports_wall_time_t now = {0, 0};
    if (driver->config.wall.ops->now_utc(driver->config.wall.ctx, &now) != PORTS_WALL_OK || now.sec < 1) return false;
    *seconds = now.sec;
    return true;
}

core_str_t pageline_host_of(core_str_t origin) {
    return (core_str_t){.ptr = origin.ptr + sizeof PAGELINE_SCHEME - 1u, .len = origin.len - (sizeof PAGELINE_SCHEME - 1u)};
}

bool pageline_origin_sound(core_str_t origin) {
    if (!core_str_starts_with(origin, core_str_from_cstr(PAGELINE_SCHEME))) return false;
    if (origin.len < sizeof PAGELINE_SCHEME || origin.len > PAGELINE_ORIGIN_MAX) return false;
    for (size_t index = sizeof PAGELINE_SCHEME - 1u; index < origin.len; index++) {
        unsigned char code = 0;
        code = (unsigned char)origin.ptr[index];
        if (code < PAGELINE_VISIBLE_LOW || code > PAGELINE_VISIBLE_HIGH || code == '/') return false;
    }
    return true;
}

uint32_t pageline_all_pages_mask(uint16_t page_count) {
    return (1u << page_count) - 1u;
}

bool pageline_is_socket_live(const pageline_slot *slot) {
    uint8_t phase = slot->phase;
    return !slot->close_pending && (phase == PAGELINE_UPGRADE_SEND || phase == PAGELINE_WAIT_GREETING || phase == PAGELINE_OPEN);
}

uint32_t pageline_active_lines(const pageline *driver) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (pageline_is_socket_live(&driver->slots[index])) count++;
    }
    return count;
}

uint32_t pageline_person_lines(const pageline *driver, uint32_t person_number) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        const pageline_slot *slot = &driver->slots[index];
        if (pageline_is_socket_live(slot) && slot->record.person.number == person_number) count++;
    }
    return count;
}

void pageline_close(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    if (driver->head_owner == index) {
        pageline_wipe(driver->head_buf, sizeof driver->head_buf);
        pageline_wipe(driver->head_text, sizeof driver->head_text);
        driver->head_len = 0;
        driver->head_owner = PAGELINE_LINES;
    }
    plis_drop_conn(driver->config.listener, index);
    pageline_wipe(slot, sizeof *slot);
}

void pageline_evict_oldest(pageline *driver, uint32_t person_number, uint64_t now_ms) {
    uint32_t oldest = PAGELINE_LINES;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        const pageline_slot *slot = &driver->slots[index];
        if (!pageline_is_socket_live(slot) || slot->record.person.number != person_number) continue;
        if (oldest == PAGELINE_LINES || slot->record.order < driver->slots[oldest].record.order) oldest = index;
    }
    if (oldest == PAGELINE_LINES) return;
    if (driver->slots[oldest].phase == PAGELINE_UPGRADE_SEND) {
        pageline_close(driver, oldest);
    } else {
        pageline_queue_close(driver, oldest, PAGELINE_CLOSE_TAKEN);
        driver->slots[oldest].send_stall_ms = pageline_later(now_ms, PAGELINE_STOP_MS);
    }
}

void pageline_close_all_stop(pageline *driver, uint64_t now_ms) {
    uint64_t deadline = pageline_later(now_ms, PAGELINE_STOP_MS);
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        pageline_slot *slot = &driver->slots[index];
        if (slot->phase == PAGELINE_FREE) continue;
        if (slot->phase == PAGELINE_WAIT_GREETING || slot->phase == PAGELINE_OPEN) {
            pageline_queue_close(driver, index, WSFRAME_CLOSE_GOING_AWAY);
            if (slot->send_stall_ms > deadline) slot->send_stall_ms = deadline;
            if (slot->phase == PAGELINE_CLOSING) pageline_pump_send(driver, index);
        } else if (slot->phase != PAGELINE_CLOSING) {
            pageline_close(driver, index);
        } else if (slot->send_stall_ms > deadline) {
            slot->send_stall_ms = deadline;
        }
    }
}

static bool pageline_open_slot(pageline *driver, uint32_t handle) {
    pageline_slot *slot;
    uint64_t now_ms = pageline_now(driver);
    if (handle >= PAGELINE_LINES || driver->slots[handle].phase != PAGELINE_FREE) {
        plis_drop_conn(driver->config.listener, handle);
        return false;
    }
    slot = &driver->slots[handle];
    slot->phase = PAGELINE_WAIT_HEAD;
    slot->head_deadline_ms = pageline_later(now_ms, PAGELINE_HEAD_MS);
    pageline_take_head(driver, handle);
    return true;
}

static bool pageline_slot_free(const pageline *driver) {
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (driver->slots[index].phase == PAGELINE_FREE) return true;
    }
    return false;
}

void pageline_accept(pageline *driver) {
    for (uint32_t round = 0; round < PAGELINE_LINES && pageline_slot_free(driver); round++) {
        uint32_t handle = 0;
        if (plis_accept(driver->config.listener, &handle) != PLIS_OK) return;
        if (!pageline_open_slot(driver, handle)) return;
        if (driver->slots[handle].phase == PAGELINE_HEAD) pageline_read_head(driver, handle);
    }
}

static bool pageline_check_expired(pageline *driver, uint32_t index, uint64_t now_ms) {
    const pageline_slot *slot = &driver->slots[index];
    if (driver->stopping && now_ms >= driver->stop_deadline_ms) {
        pageline_close(driver, index);
        return true;
    }
    if ((slot->phase == PAGELINE_WAIT_HEAD || slot->phase == PAGELINE_HEAD) && now_ms >= slot->head_deadline_ms) {
        pageline_close(driver, index);
        return true;
    }
    if (pageline_send_pending(slot) && now_ms >= slot->send_stall_ms) {
        pageline_close(driver, index);
        return true;
    }
    if (slot->phase == PAGELINE_WAIT_GREETING && now_ms >= slot->greeting_deadline_ms) {
        pageline_close(driver, index);
        return true;
    }
    return false;
}

static bool pageline_check_session(pageline *driver, uint32_t index, const pageline_moment *moment) {
    pageline_slot *slot = &driver->slots[index];
    if (!pageline_is_socket_live(slot)) return false;
    if (!moment->wall_known || moment->now_utc >= slot->record.sign_in_end_utc) {
        pageline_queue_over(driver, index);
        return true;
    }
    if (slot->phase == PAGELINE_OPEN && moment->mono_ms >= slot->rights_due_ms) {
        slot->rights_due_ms = pageline_later(moment->mono_ms, PAGELINE_RIGHTS_MS);
        if (!pageline_rights_ok(driver, index, moment->now_utc, moment->wall_known)) {
            pageline_queue_over(driver, index);
            return true;
        }
    }
    return false;
}

static bool pageline_slot_can_run(const pageline_slot *slot) {
    uint8_t phase = slot->phase;
    return phase == PAGELINE_WAIT_GREETING || phase == PAGELINE_OPEN;
}

static void pageline_close_quiet(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    if (pageline_send_pending(slot)) {
        pageline_close(driver, index);
        return;
    }
    pageline_queue_close(driver, index, WSFRAME_CLOSE_NORMAL);
    if (slot->phase == PAGELINE_CLOSING) pageline_pump_send(driver, index);
}

static void pageline_service_open(pageline *driver, uint32_t index, const pageline_moment *moment) {
    pageline_slot *slot = &driver->slots[index];
    if (slot->record.over_queued) {
        pageline_queue_over(driver, index);
        return;
    }
    if (moment->mono_ms >= pageline_later(slot->last_heard_ms, PAGELINE_QUIET_MS)) {
        pageline_close_quiet(driver, index);
        return;
    }
    if (pageline_slot_can_run(slot)) pageline_consume_input(driver, index);
    if (slot->record.over_queued) {
        pageline_queue_over(driver, index);
        return;
    }
    if (slot->phase == PAGELINE_OPEN && !pageline_send_pending(slot)) pageline_flush_owed(driver, index, moment->now_utc, moment->wall_known);
}

void pageline_service(pageline *driver, uint32_t index, const pageline_moment *moment) {
    pageline_slot *slot = &driver->slots[index];
    if (slot->phase == PAGELINE_FREE || pageline_check_expired(driver, index, moment->mono_ms)) return;
    if (slot->phase == PAGELINE_WAIT_HEAD) pageline_take_head(driver, index);
    if (slot->phase == PAGELINE_HEAD) pageline_read_head(driver, index);
    if (pageline_send_pending(slot)) pageline_pump_send(driver, index);
    if (!pageline_slot_can_run(slot)) return;
    if (pageline_check_session(driver, index, moment) && slot->phase == PAGELINE_CLOSING) return;
    pageline_service_open(driver, index, moment);
}
