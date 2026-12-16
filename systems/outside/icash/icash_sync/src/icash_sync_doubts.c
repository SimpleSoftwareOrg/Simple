#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"
#include "systems/outside/icash/icash_text/icash_text.h"

enum { BYTE_BITS = 8, WORD_BYTES = 4, WHICH_AT = 4, REV_AT = 8 };

static const char no_answer[] = "iCash didn't answer";
static const char not_there[] = "iCash didn't answer twice; check iCash, then change it again";
static const char cut_list[] = "iCash's list came back incomplete; look in iCash first";
static const char no_name[] = "New on iCash";

_Static_assert(sizeof no_answer <= POS_REASON_BYTES, "the reason of a held add fits");
_Static_assert(sizeof not_there <= POS_REASON_BYTES, "the reason of a stopped add fits");
_Static_assert(sizeof cut_list <= POS_REASON_BYTES, "the reason of an unchecked add fits");

void icash_sync_doubt_unanswered(icash_sync_sync *sync, uint16_t operation, uint32_t change) {
    bool item = operation == ICASH_OP_ADD;
    icash_sync_doubt *doubt = &sync->doubts.adds[item ? ICASH_SYNC_ADD_ITEM : ICASH_SYNC_ADD_GROUP];
    uint8_t sends;
    if ((!item && operation != ICASH_OP_GROUP_ADD) || change == 0) return;
    if (doubt->change != change || doubt->told_rev != 0) memset(doubt, 0, sizeof *doubt);
    sends = icash_sync_up(doubt->sends);
    doubt->change = change;
    doubt->sends = sends;
    doubt->listings = 0;
    doubt->cuts = 0;
    doubt->absent_utc = 0;
}

void icash_sync_doubt_listed(icash_sync_sync *sync, uint32_t which, int64_t seconds) {
    icash_sync_doubt *doubt = &sync->doubts.adds[which];
    doubt->cuts = 0;
    if (seconds <= 0 || doubt->change == 0 || doubt->listings >= ICASH_SYNC_ADD_LISTINGS) return;
    if (doubt->listings == 0 || seconds < doubt->absent_utc) {
        doubt->listings = 1;
        doubt->absent_utc = seconds;
        return;
    }
    if (doubt->absent_utc <= seconds - ICASH_SYNC_ADD_APART_S) doubt->listings = ICASH_SYNC_ADD_LISTINGS;
}

void icash_sync_doubt_cut(icash_sync_sync *sync, uint32_t which) {
    icash_sync_doubt *doubt = &sync->doubts.adds[which];
    if (doubt->change != 0) doubt->cuts = icash_sync_up(doubt->cuts);
}

void icash_sync_doubt_told(icash_sync_sync *sync, uint32_t which, const pos_failure *event) {
    icash_sync_doubt *doubt = &sync->doubts.adds[which];
    if (sync->operation != ICASH_SYNC_OPERATION_NONE || doubt->change != event->change) return;
    doubt->told_rev = event->rev;
}

static void on_held(icash_sync_sync *sync, uint32_t which, const pos_failure *event) {
    icash_sync_doubt *doubt = &sync->doubts.adds[which];
    if (doubt->change == event->change) doubt->shown_rev = event->rev;
}

void icash_sync_sync_on_change_held(icash_sync_sync *state, const ev_head *head, const pos_failure *event) {
    (void)head;
    on_held(state, ICASH_SYNC_ADD_ITEM, event);
}

void icash_sync_sync_on_category_held(icash_sync_sync *state, const ev_head *head, const pos_failure *event) {
    (void)head;
    on_held(state, ICASH_SYNC_ADD_GROUP, event);
}

static void put_word(uint8_t *place, uint32_t value) {
    for (uint32_t index = 0; index < WORD_BYTES; index++) place[index] = (value >> (BYTE_BITS * index)) & UINT8_MAX;
}

static void raise_stop(ev_out *out, uint32_t which, const icash_sync_doubtful *found) {
    core_str_t title = found->name.len == 0 ? core_str_from_cstr(no_name) : found->name;
    notify_raise raise = {.kind = NOTIFY_KIND_POS_UNCONFIRMED};
    unsigned char *tail;
    title.len = icash_text_cut(title, NOTIFY_TITLE_MAX);
    raise.title_bytes = title.len & UINT16_MAX;
    put_word(raise.subject, found->change);
    put_word(raise.subject + WHICH_AT, which + 1u);
    put_word(raise.subject + REV_AT, found->rev);
    tail = icash_sync_emit_raise(out, &raise, raise.title_bytes);
    if (tail == NULL) return;
    memcpy(tail, title.ptr, title.len);
    ev_commit(out);
}

static pos_failure failure_of(const icash_sync_doubtful *found, const char *reason) {
    pos_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.change = found->change;
    failure.rev = found->rev;
    memcpy(failure.reason, reason, strlen(reason));
    return failure;
}

static void tell_held(icash_sync_after *after, uint32_t which, const pos_failure *held, ev_out *out) {
    if (which == ICASH_SYNC_ADD_ITEM ? !icash_sync_emit_change_held(out, held) : !icash_sync_emit_category_held(out, held)) return;
    if (after != NULL) on_held(&after->sync, which, held);
}

static void tell_stop(icash_sync_after *after, uint32_t which, const icash_sync_doubtful *found, ev_out *out) {
    const icash_sync_doubt *doubt = after == NULL ? NULL : &after->sync.doubts.adds[which];
    bool cut = doubt != NULL && doubt->cuts >= ICASH_SYNC_ADD_CUTS;
    pos_failure stopped = failure_of(found, cut ? cut_list : not_there);
    bool item = which == ICASH_SYNC_ADD_ITEM;
    if (item ? !icash_sync_emit_change_refused(out, &stopped) : !icash_sync_emit_category_refused(out, &stopped)) return;
    if (after != NULL) icash_sync_doubt_told(&after->sync, which, &stopped);
    raise_stop(out, which, found);
}

bool icash_sync_doubts_decide(const icash_sync_sync *sync, const outside_money_money *money, ev_out *out) {
    for (uint32_t which = 0; which < ICASH_SYNC_ADDS; which++) {
        icash_sync_doubtful found;
        icash_sync_tell tell = icash_sync_add_tell(sync, money, which, &found);
        pos_failure held;
        if (tell == ICASH_SYNC_TELL_NOTHING) continue;
        if (tell == ICASH_SYNC_TELL_STOP) {
            tell_stop(icash_sync_after_of(out), which, &found, out);
            return true;
        }
        held = failure_of(&found, no_answer);
        tell_held(icash_sync_after_of(out), which, &held, out);
        return true;
    }
    return false;
}
