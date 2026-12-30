#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evstep/src/evstep_internal.h"

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "a stored head is the little-endian image of ev_head");

typedef struct emit_sums {
    uint32_t shared_bytes;
    uint16_t counts[EV_MAX_EMITS];
} emit_sums;

static bool head_expected(const evstep_work *work, const ev_head *head) {
    if (head->seq != 0 || head->reserved != 0) return false;
    return head->cause == work->turn.seq && head->time_us == work->time_us;
}

static bool frame_holds(const evstep_work *work, const rawfile_record *parsed, uint32_t size) {
    if (parsed->type != RAWFILE_EVENT || parsed->size != size) return false;
    return parsed->system == (uint32_t)work->system + 1u;
}

static bool payload_holds(const evstep_work *work, const rawfile_record *parsed) {
    const evplan_kind *row = evplan_kind_of(work->plan, work->system, parsed->head.kind);
    const ev_entry *entry = row == NULL ? NULL : row->entry;
    if (evcat_layout(entry, parsed->payload, parsed->head.len) != EVCAT_VALID) return false;
    return evcat_values(entry, parsed->payload, parsed->head.len) == EVCAT_VALID;
}

static uint32_t output_holds(evstep_work *work, uint32_t offset, uint64_t seq, ev_head *stored) {
    unsigned char *record = work->area->bytes + offset;
    rawfile_record parsed;
    ev_head head;
    uint32_t size;
    if ((uint64_t)offset + EVSTEP_EVENT_PAYLOAD_AT > work->end) return 0;
    memcpy(&head, record + RAWFILE_EVENT_HEAD_AT, sizeof head);
    *stored = head;
    size = rawfile_event_bytes(RAWFILE_EVENT, head.len);
    if (!head_expected(work, &head) || size == 0 || (uint64_t)offset + size > work->end) return 0;
    head.seq = seq;
    memcpy(record + RAWFILE_EVENT_HEAD_AT, &head, sizeof head);
    if (!rawfile_seal(record, size) || !rawfile_parse(record, size, offset, &parsed)) return 0;
    if (!frame_holds(work, &parsed, size)) return 0;
    return payload_holds(work, &parsed) ? size : 0;
}

static bool counted(const evstep_work *work, emit_sums *sums, const ev_head *head) {
    uint16_t row = evstep_emit_row(&work->turn, head->kind);
    const ev_emit *emit;
    if (row == EVPLAN_NONE) return false;
    emit = &work->turn.handler->emits[row];
    sums->counts[row]++;
    if (sums->counts[row] > emit->most) return false;
    if (emit->bytes == 0) return true;
    sums->shared_bytes += head->len;
    return sums->shared_bytes <= emit->bytes;
}

static bool outputs_hold(evstep_work *work, uint16_t *kind) {
    emit_sums sums;
    ev_head head = {.kind = EV_NO_KIND};
    uint32_t offset = work->turn.first;
    uint32_t seen = 0;
    memset(&sums, 0, sizeof sums);
    while (offset < work->end) {
        uint32_t size = output_holds(work, offset, work->next_seq + seen, &head);
        *kind = head.kind;
        if (size == 0 || !counted(work, &sums, &head)) return false;
        offset += size;
        seen++;
    }
    return seen == work->turn.committed;
}

static ev_refusal turn_refusal(evstep_work *work, uint16_t *kind) {
    if (work->guard.plan_changed) return EV_REFUSED_STATE_CHANGED;
    if (work->turn.open) {
        *kind = work->turn.open_kind;
        return EV_REFUSED_OPEN_RESERVATION;
    }
    if (!outputs_hold(work, kind)) return EV_REFUSED_INVALID_EMIT;
    *kind = EV_NO_KIND;
    if (!work->engine->check_states) return EV_REFUSED_NONE;
    return evstep_guard_after(work);
}

void evstep_close_turn(evstep_work *work) {
    uint16_t kind = EV_NO_KIND;
    ev_refusal reason;
    if (work->fault.reason != EV_REFUSED_NONE) return;
    reason = turn_refusal(work, &kind);
    if (reason != EV_REFUSED_NONE && work->guard.unnamed) evstep_refuse_unnamed(work, reason);
    if (reason != EV_REFUSED_NONE) {
        evstep_refuse(work, reason, kind);
        return;
    }
    work->next_seq += work->turn.committed;
    work->records += work->turn.committed;
}
