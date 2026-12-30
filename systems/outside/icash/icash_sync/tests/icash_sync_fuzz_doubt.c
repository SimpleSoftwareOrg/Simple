#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_fuzz.h"

static bool refusal(const ev_entry *entry) {
    return entry == &pos_change_refused_entry || entry == &pos_category_refused_entry;
}

bool fuzz_doubt_held(const ev_entry *entry) {
    return entry == &pos_change_held_entry || entry == &pos_category_held_entry;
}

void fuzz_doubt_told(icash_sync_sync *expected, const icash_sync_sync *before, const ev_entry *entry,
                     const unsigned char *payload) {
    bool item = entry == &pos_change_refused_entry || entry == &pos_change_held_entry;
    icash_sync_doubt *doubt = &expected->doubts.adds[item ? ICASH_SYNC_ADD_ITEM : ICASH_SYNC_ADD_GROUP];
    pos_failure failure;
    if (!refusal(entry) && !fuzz_doubt_held(entry)) return;
    memcpy(&failure, payload, sizeof failure);
    if (failure.change != doubt->change) return;
    if (fuzz_doubt_held(entry)) doubt->shown_rev = failure.rev;
    else if (before->operation == 0) doubt->told_rev = failure.rev;
}

static bool waits(uint32_t which, uint32_t change, uint32_t *rev) {
    outside_money_change_info item;
    outside_money_push group;
    if (change == 0) return false;
    if (which == ICASH_SYNC_ADD_ITEM) {
        if (!outside_money_change_get(fuzz_host_money(), change, &item)) return false;
        *rev = item.rev;
        return item.state == POS_STATE_WAITING && item.pos_id == 0;
    }
    if (!outside_money_category_push(fuzz_host_money(), change, &group)) return false;
    *rev = group.rev;
    return group.state == POS_STATE_WAITING && group.kind == POS_CHANGE_ADD;
}

static bool stops(const icash_sync_doubt *doubt) {
    return doubt->cuts >= ICASH_SYNC_ADD_CUTS ||
           (doubt->listings >= ICASH_SYNC_ADD_LISTINGS && doubt->sends >= ICASH_SYNC_ADD_SENDS);
}

uint32_t fuzz_doubt_owed(const icash_sync_sync *sync) {
    for (uint32_t which = 0; which < ICASH_SYNC_ADDS; which++) {
        const icash_sync_doubt *doubt = &sync->doubts.adds[which];
        uint32_t rev = 0;
        if (doubt->told_rev != 0 || !waits(which, doubt->change, &rev)) continue;
        if (stops(doubt) || doubt->shown_rev != rev) return which;
    }
    return ICASH_SYNC_ADDS;
}

static bool raise_holds(uint32_t change) {
    ev_head head;
    const unsigned char *payload = NULL;
    notify_raise raise;
    uint32_t subject;
    if (!icash_sync_fuzz_output_at(1, &head, &payload) || head.kind != OUTSIDE_FOREIGN_NOTIFY_RAISE) return false;
    memcpy(&raise, payload, sizeof raise);
    memcpy(&subject, raise.subject, sizeof subject);
    return raise.kind == NOTIFY_KIND_POS_UNCONFIRMED && raise.title_bytes != 0 && subject == change;
}

bool fuzz_doubt_tells(const icash_sync_sync *sync, uint32_t which) {
    static const uint16_t held[] = {OUTSIDE_FOREIGN_POS_CHANGE_HELD, OUTSIDE_FOREIGN_POS_CATEGORY_HELD};
    static const uint16_t refused[] = {OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED};
    const icash_sync_doubt *doubt = &sync->doubts.adds[which];
    bool stop = stops(doubt);
    uint32_t rev = 0;
    pos_failure told;
    if (!waits(which, doubt->change, &rev) || icash_sync_fuzz_outputs() != (stop ? 2u : 1u)) return false;
    if (!icash_sync_fuzz_output(stop ? refused[which] : held[which], &told, sizeof told)) return false;
    if (told.change != doubt->change || told.rev != rev || told.reason[0] == 0) return false;
    return !stop || raise_holds(told.change);
}
