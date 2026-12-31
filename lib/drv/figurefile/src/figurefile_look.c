#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/figurefile/src/figurefile_parts.h"

enum { FIGUREFILE_NS_PER_MS = 1000000 };

static bool figurefile_same(const figurefile_mark *left, const figurefile_mark *right) {
    if (left->size != right->size || left->number != right->number || left->plain != right->plain) return false;
    return left->changed_s == right->changed_s && left->changed_ns == right->changed_ns;
}

static void figurefile_refuse(figurefile_slot *slot, figurefile_fault fault) {
    slot->state = FIGUREFILE_REFUSED;
    slot->fault = fault;
}

static void figurefile_lose(figurefile_slot *slot, figurefile_state state, figurefile_refusal refusal) {
    slot->is_seen = false;
    slot->is_done = false;
    slot->state = state;
    slot->fault = (figurefile_fault){.refusal = refusal, .line = 0};
}

static void figurefile_failed(figurefile_slot *slot, int64_t result) {
    if (result == -ENOENT) {
        figurefile_lose(slot, FIGUREFILE_GONE, FIGUREFILE_FINE);
    } else {
        figurefile_lose(slot, FIGUREFILE_REFUSED, FIGUREFILE_CANNOT_OPEN);
    }
}

static void figurefile_give(figurefile *files, uint32_t file) {
    figurefile_slot *slot = &files->slot[file];
    figurefile_table *table = &files->table;
    slot->state = FIGUREFILE_GOOD;
    slot->fault = (figurefile_fault){.refusal = FIGUREFILE_FINE, .line = 0};
    slot->rows = table->rows;
    slot->has_rows = true;
    slot->written_ms = figurefile_ms(slot->done.changed_s, slot->done.changed_ns / FIGUREFILE_NS_PER_MS);
    table->file = file;
    table->name = core_str_from_cstr(slot->name);
    table->written_ms = slot->written_ms;
    files->config.take->take(files->config.take_context, table);
}

static void figurefile_judge(figurefile *files, uint32_t file, core_str_t text) {
    figurefile_slot *slot = &files->slot[file];
    figurefile_fault fault = figurefile_read(text, &files->table);
    slot->done = slot->seen;
    slot->is_done = true;
    if (fault.refusal == FIGUREFILE_FINE) {
        figurefile_give(files, file);
    } else {
        figurefile_refuse(slot, fault);
    }
}

static void figurefile_open(figurefile *files, uint32_t file) {
    figurefile_slot *slot = &files->slot[file];
    figurefile_reading reading = {.bytes = files->bytes, .capacity = sizeof files->bytes};
    int64_t result = files->config.sys->read(files->config.sys_context, slot->address, &reading);
    if (result != 0) {
        figurefile_failed(slot, result);
        return;
    }
    if (!figurefile_same(&reading.mark, &slot->seen) || reading.length != reading.mark.size) {
        slot->seen = reading.mark;
        return;
    }
    figurefile_judge(files, file, (core_str_t){.ptr = files->bytes, .len = reading.length});
}

static void figurefile_refuse_big(figurefile_slot *slot) {
    slot->done = slot->seen;
    slot->is_done = true;
    figurefile_refuse(slot, (figurefile_fault){.refusal = FIGUREFILE_TOO_BIG, .line = 0});
}

static bool figurefile_rests(figurefile_slot *slot, const figurefile_mark *mark) {
    bool rests = slot->is_seen && figurefile_same(mark, &slot->seen);
    slot->seen = *mark;
    slot->is_seen = true;
    return rests;
}

void figurefile_look(figurefile *files, uint32_t file) {
    figurefile_slot *slot = &files->slot[file];
    figurefile_mark mark = {0};
    int64_t result = files->config.sys->see(files->config.sys_context, slot->address, &mark);
    if (result != 0) {
        figurefile_failed(slot, result);
        return;
    }
    if (!mark.plain) {
        figurefile_lose(slot, FIGUREFILE_REFUSED, FIGUREFILE_NOT_PLAIN);
        return;
    }
    if (!figurefile_rests(slot, &mark)) return;
    if (slot->is_done && figurefile_same(&mark, &slot->done)) return;
    if (mark.size > FIGUREFILE_BYTES) {
        figurefile_refuse_big(slot);
    } else {
        figurefile_open(files, file);
    }
}
