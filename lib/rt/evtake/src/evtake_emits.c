#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtake/src/evtake_internal.h"

static uint16_t relocate_kind(const evplan_instance *instance, uint16_t kind) {
    uint32_t slot = (uint32_t)kind % EV_SCOPE_KINDS;
    if (kind / EV_SCOPE_KINDS != EV_SCOPE_SLOT) return kind;
    if (slot >= instance->view.slot_count || slot >= EV_MAX_SLOTS) return EV_NO_KIND;
    return instance->slots[slot];
}

static uint32_t handler_emit_limit(const evplan_instance *instance, uint16_t handler_row, uint16_t target_kind) {
    const ev_module *module = instance == NULL ? NULL : instance->module;
    const ev_handler *handler;
    uint16_t count;
    if (module == NULL || module->handlers == NULL || module->handler_count > EV_MAX_HANDLERS) return 0;
    if (handler_row >= module->handler_count) return 0;
    handler = &module->handlers[handler_row];
    count = handler->emits == NULL || handler->emit_count > EV_MAX_EMITS ? 0 : handler->emit_count;
    for (uint16_t index = 0; index < count; index++) {
        if (relocate_kind(instance, handler->emits[index].kind) == target_kind) return handler->emits[index].most;
    }
    return 0;
}

static uint32_t add_saturated(uint32_t total, uint32_t amount) {
    if (amount > UINT32_MAX - total) return UINT32_MAX;
    return total + amount;
}

static uint32_t allowed_emits(const evplan *plan, uint16_t system, uint16_t parent_kind, uint16_t target_kind) {
    const evplan_kind *row = evplan_kind_of(plan, system, parent_kind);
    uint32_t total = 0;
    if (row == NULL) return 0;
    for (uint16_t index = 0; index < row->handler_count; index++) {
        const evplan_ref *ref;
        const evplan_instance *instance;
        if (index > UINT32_MAX - row->handlers) continue;
        ref = evplan_ref_at(plan, row->handlers + index);
        if (ref == NULL) continue;
        instance = evplan_instance_at(plan, system, ref->instance);
        total = add_saturated(total, handler_emit_limit(instance, ref->row, target_kind));
    }
    return total;
}

static bool advance_parent(evtake_work *work, uint32_t limit_offset, uint64_t cause) {
    uint32_t cursor = work->cause.has_parent ? work->cause.parent_offset : 0;
    rawfile_record parent;
    while (cursor < limit_offset) {
        if (!rawfile_parse(work->bytes + cursor, limit_offset - cursor, cursor, &parent)) return false;
        if (parent.head.seq == cause) {
            work->cause.parent_offset = cursor;
            work->cause.parent_kind = parent.head.kind;
            work->cause.run_start = limit_offset;
            work->cause.used = 0;
            work->cause.current_cause = cause;
            work->cause.has_parent = true;
            return true;
        }
        cursor += parent.size;
    }
    return false;
}

static uint32_t scan_run_count(const evtake_work *work, uint32_t limit_offset, uint16_t kind) {
    uint32_t cursor = work->cause.run_start;
    uint32_t total = 0;
    rawfile_record item;
    while (cursor < limit_offset) {
        if (!rawfile_parse(work->bytes + cursor, limit_offset - cursor, cursor, &item)) return UINT32_MAX;
        if (item.head.kind == kind) total++;
        cursor += item.size;
    }
    return total + 1u;
}

static uint32_t count_for_cause(evtake_work *work, uint32_t limit_offset, uint16_t kind) {
    evtake_cause_state *state = &work->cause;
    for (uint16_t index = 0; index < state->used; index++) {
        if (state->kinds[index] == kind) {
            state->counts[index]++;
            return state->counts[index];
        }
    }
    if (state->used < EVTAKE_CACHE_KINDS) {
        state->kinds[state->used] = kind;
        state->counts[state->used] = 1;
        state->used++;
        return 1;
    }
    return scan_run_count(work, limit_offset, kind);
}

evtake_rc evtake_check_emit(evtake_work *work, uint32_t offset, const rawfile_record *record) {
    uint64_t cause = record->head.cause;
    uint32_t allowed;
    uint32_t seen;
    if (work->cause.has_parent && cause < work->cause.current_cause) return EVTAKE_CAUSE;
    if (!work->cause.has_parent || cause != work->cause.current_cause) {
        if (!advance_parent(work, offset, cause)) return EVTAKE_CAUSE;
    }
    allowed = allowed_emits(work->plan, work->input->system, work->cause.parent_kind, record->head.kind);
    seen = count_for_cause(work, offset, record->head.kind);
    if (seen > allowed) return EVTAKE_TOO_MANY;
    return EVTAKE_OK;
}
