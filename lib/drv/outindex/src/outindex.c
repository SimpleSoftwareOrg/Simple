#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/outindex/src/outindex_parts.h"

enum { TENS = 10 };

_Static_assert(OUTINDEX_FOLDER_BYTES + OUTINDEX_NAME_BYTES + 8 <= OUTINDEX_PATH_BYTES, "the longest folder has room for the name of a lock");
_Static_assert(OUTINDEX_PLACES <= TENS * TENS && OUTINDEX_SLOTS <= TENS * TENS, "a number has two digits");

core_str_t outindex_name(char text[OUTINDEX_NAME_BYTES], const char *word, uint32_t number) {
    core_buf_t into;
    (void)core_buf_init(&into, text, OUTINDEX_NAME_BYTES);
    core_buf_put_str(&into, core_str_from_cstr(word));
    core_buf_put_char(&into, '-');
    core_buf_put_u64(&into, number / TENS);
    core_buf_put_u64(&into, number % TENS);
    return core_buf_str(&into);
}

outindex_rc outindex_lock(outindex *index, ports_lock_t lock, core_str_t name, uint64_t wait_ms) {
    const uint64_t deadline_ms = index->ports.clock.ops->now_ms(index->ports.clock.ctx) + wait_ms;
    core_buf_t into;
    (void)core_buf_init(&into, index->path + index->folder_bytes, sizeof index->path - index->folder_bytes);
    core_buf_put_char(&into, '/');
    core_buf_put_str(&into, name);
    core_buf_put_str(&into, core_str_from_cstr(".lock"));
    const core_str_t path = {index->path, index->folder_bytes + core_buf_len(&into)};
    const ports_lock_err_t said = lock.ops->acquire(lock.ctx, path, deadline_ms);
    if (said == PORTS_LOCK_OK) return OUTINDEX_OK;
    return said == PORTS_LOCK_E_BUSY ? OUTINDEX_BUSY : OUTINDEX_FAILED;
}

void outindex_unlock(ports_lock_t lock) {
    if (lock.ops->held(lock.ctx)) (void)lock.ops->release(lock.ctx);
}

outindex_rc outindex_hold(outindex *index) {
    if (!index->ready || index->held) return OUTINDEX_ARGUMENT;
    outindex_rc said = outindex_lock(index, index->ports.file_lock, core_str_from_cstr("index"), OUTINDEX_WAIT_MS);
    if (said != OUTINDEX_OK) return said;
    said = outindex_catch_up(index);
    index->held = said == OUTINDEX_OK;
    if (!index->held) outindex_unlock(index->ports.file_lock);
    return said;
}

void outindex_release(outindex *index) {
    if (!index->ready || !index->held) return;
    index->held = false;
    outindex_unlock(index->ports.file_lock);
}

outindex_visit outindex_enter(outindex *index) {
    if (!index->ready || !index->held) return (outindex_visit){outindex_hold(index), true};
    return (outindex_visit){index->doubtful ? outindex_catch_up(index) : OUTINDEX_OK, false};
}

outindex_rc outindex_leave(outindex *index, outindex_visit visit) {
    if (visit.opened) outindex_release(index);
    return visit.said;
}

outindex_rc outindex_open(outindex *index, const outindex_ports *ports) {
    const core_str_t folder = ports->folder;
    index->ready = false;
    if (folder.ptr == NULL || folder.len == 0u || folder.len > OUTINDEX_FOLDER_BYTES) return OUTINDEX_ARGUMENT;
    index->ports = *ports;
    memcpy(index->path, folder.ptr, folder.len);
    index->folder_bytes = folder.len;
    index->held = false;
    index->slot = OUTINDEX_SLOTS;
    index->place = OUTINDEX_PLACES;
    index->own.count = 0;
    index->waiting = 0;
    index->generation = 0;
    index->ready = true;
    const outindex_rc said = outindex_hold(index);
    outindex_release(index);
    index->ready = said == OUTINDEX_OK;
    return said;
}

void outindex_close(outindex *index) {
    outindex_release(index);
    if (index->ready) {
        outindex_unlock(index->ports.slot_lock);
        outindex_unlock(index->ports.pins_lock);
    }
    index->ready = false;
}
