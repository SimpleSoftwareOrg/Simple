#include <stddef.h>

#include "systems/outside/icash/icash_sync_next/icash_sync_next.h"

static bool waiting_item(const outside_money_money *money, uint32_t change, icash_sync_doubtful *found) {
    outside_money_change_info info;
    if (!outside_money_change_get(money, change, &info)) return false;
    *found = (icash_sync_doubtful){.name = info.name, .change = change, .rev = info.rev};
    return info.state == POS_STATE_WAITING && info.pos_id == 0;
}

static bool waiting_group(const outside_money_money *money, uint32_t change, icash_sync_doubtful *found) {
    outside_money_push push;
    if (!outside_money_category_push(money, change, &push)) return false;
    *found = (icash_sync_doubtful){.name = push.name, .change = change, .rev = push.rev};
    return push.state == POS_STATE_WAITING && push.kind == POS_CHANGE_ADD;
}

static bool in_doubt(const icash_sync_doubt *doubt, const outside_money_money *money, uint32_t which,
                     icash_sync_doubtful *found) {
    bool waits;
    if (doubt->change == 0 || money == NULL) return false;
    waits = which == ICASH_SYNC_ADD_ITEM ? waiting_item(money, doubt->change, found)
                                         : waiting_group(money, doubt->change, found);
    return waits && (doubt->told_rev == 0 || doubt->told_rev == found->rev);
}

static bool may_repeat(const icash_sync_doubt *doubt) {
    return doubt->listings >= ICASH_SYNC_ADD_LISTINGS && doubt->sends < ICASH_SYNC_ADD_SENDS;
}

static bool at_end(const icash_sync_doubt *doubt) {
    if (doubt->cuts >= ICASH_SYNC_ADD_CUTS) return true;
    return doubt->listings >= ICASH_SYNC_ADD_LISTINGS && doubt->sends >= ICASH_SYNC_ADD_SENDS;
}

bool icash_sync_add_held(const icash_sync_sync *sync, const outside_money_money *money, uint32_t which) {
    const icash_sync_doubt *doubt = &sync->doubts.adds[which];
    icash_sync_doubtful found;
    return in_doubt(doubt, money, which, &found) && (doubt->told_rev != 0 || !may_repeat(doubt));
}

icash_sync_tell icash_sync_add_tell(const icash_sync_sync *sync, const outside_money_money *money, uint32_t which,
                                    icash_sync_doubtful *found) {
    const icash_sync_doubt *doubt = &sync->doubts.adds[which];
    if (!in_doubt(doubt, money, which, found) || doubt->told_rev != 0) return ICASH_SYNC_TELL_NOTHING;
    if (at_end(doubt)) return ICASH_SYNC_TELL_STOP;
    return doubt->shown_rev == found->rev ? ICASH_SYNC_TELL_NOTHING : ICASH_SYNC_TELL_HELD;
}

bool icash_sync_tells(const icash_sync_sync *sync, const outside_money_money *money) {
    icash_sync_doubtful found;
    for (uint32_t which = 0; which < ICASH_SYNC_ADDS; which++) {
        if (icash_sync_add_tell(sync, money, which, &found) != ICASH_SYNC_TELL_NOTHING) return true;
    }
    return false;
}
