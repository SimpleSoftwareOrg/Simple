#include "systems/outside/icash/icash_sync_next/src/icash_sync_plan.h"

static uint32_t next_push(const icash_sync_sync *sync, const outside_money_money *money, outside_money_change_info *change) {
    bool held = icash_sync_add_held(sync, money, ICASH_SYNC_ADD_ITEM);
    uint32_t waiting = outside_money_next_waiting(money, 0);
    while (waiting != 0) {
        if (!outside_money_change_get(money, waiting, change)) return 0;
        if (!held || change->pos_id != 0) return waiting;
        waiting = outside_money_next_waiting(money, waiting);
    }
    return 0;
}

static uint32_t next_category(const icash_sync_sync *sync, const outside_money_money *money, outside_money_push *push) {
    bool held = icash_sync_add_held(sync, money, ICASH_SYNC_ADD_GROUP);
    uint32_t waiting = outside_money_category_next_waiting(money, 0);
    while (waiting != 0) {
        if (!outside_money_category_push(money, waiting, push)) return 0;
        if (!held || push->kind != POS_CHANGE_ADD) return waiting;
        waiting = outside_money_category_next_waiting(money, waiting);
    }
    return 0;
}

bool icash_sync_pick_push(const icash_sync_sync *sync, const outside_money_money *money, icash_sync_plan *pick) {
    outside_money_change_info change;
    uint32_t waiting = next_push(sync, money, &change);
    if (waiting == 0) return false;
    if (sync->pull_before_push != 0 || sync->pulled == 0) return icash_sync_pull_first_page(pick);
    pick->operation = change.pos_id == 0 ? ICASH_OP_ADD : ICASH_OP_UPDATE;
    pick->arg.item_id = waiting;
    pick->arg.rev = change.rev;
    return true;
}

bool icash_sync_pick_category(const icash_sync_sync *sync, const outside_money_money *money, icash_sync_plan *pick) {
    outside_money_push push;
    uint32_t waiting;
    if (sync->groups_listed == 0 || sync->groups_before_push != 0) return false;
    waiting = next_category(sync, money, &push);
    if (waiting == 0) return false;
    pick->operation = push.kind == POS_CHANGE_ADD ? ICASH_OP_GROUP_ADD : ICASH_OP_GROUP_UPDATE;
    pick->arg.item_id = waiting;
    pick->arg.rev = push.rev;
    pick->arg.group = push.kind == POS_CHANGE_ADD ? 0 : push.group;
    return true;
}

static bool change_moved_on(const outside_money_money *money, uint16_t operation, const icash_arg *arg) {
    outside_money_change_info change;
    if (!outside_money_change_get(money, arg->item_id, &change)) return true;
    if (change.state != POS_STATE_WAITING || change.rev != arg->rev) return true;
    if (outside_money_group_is_local(change.group)) return true;
    return operation == ICASH_OP_ADD ? change.pos_id != 0 : change.pos_id == 0;
}

static bool category_moved_on(const outside_money_money *money, uint16_t operation, const icash_arg *arg) {
    outside_money_push push;
    if (!outside_money_category_push(money, arg->item_id, &push)) return true;
    if (push.state != POS_STATE_WAITING || push.rev != arg->rev || !push.pushable) return true;
    if (operation == ICASH_OP_GROUP_ADD) return push.kind != POS_CHANGE_ADD;
    return push.kind != POS_CHANGE_UPDATE || push.group != arg->group;
}

bool icash_sync_push_moved_on(const outside_money_money *money, uint16_t operation, const icash_arg *arg) {
    if (icash_sync_is_group_write(operation)) return category_moved_on(money, operation, arg);
    return change_moved_on(money, operation, arg);
}
