#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum {
    KEY_ID,
    KEY_STATUS,
    KEY_FORBID,
    KEY_PRICE,
    KEY_TAX,
    KEY_UNIT,
    KEY_INV,
    KEY_GROUP_IDS,
    KEY_GROUP_NAMES,
    KEY_NAME,
    KEY_COUNT
};

enum {
    REQUIRED = (1u << KEY_ID) | (1u << KEY_STATUS) | (1u << KEY_FORBID) | (1u << KEY_PRICE) | (1u << KEY_INV) |
               (1u << KEY_NAME)
};

static const char *const item_keys[KEY_COUNT] = {
    "SaleItemID", "SaleItemStatus", "SaleItemForbidSales", "SaleItemSellPrice", "SaleItemTaxGroupID",
    "SaleItemPrimaryMeasureUnitID", "SaleItemInventoryID", "SaleItemGroupID", "SaleItemGroupName", "SaleItemName",
};

static bool item_status(const menu_reader *reader, jpull_kind_t kind, uint8_t *status) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    if (icash_parse_menu_text_is(text, "Normal")) *status = POS_STATUS_NORMAL;
    else if (icash_parse_menu_text_is(text, "Deleted")) *status = POS_STATUS_DELETED;
    else return false;
    return true;
}

static bool flag_value(const menu_reader *reader, jpull_kind_t kind, uint8_t *flag) {
    uint32_t value;
    if (kind == JP_NULL || !icash_parse_menu_value_u32(reader, kind, true, &value) || value > 1) return false;
    *flag = (uint8_t)value;
    return true;
}

static bool inv_value(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    return icash_text_copy_cut(text, row->inv, POS_INV_BYTES, &row->inv_cut);
}

static bool group_list(core_str_t text, menu_item_row *row) {
    core_str_t rest = text, part;
    uint32_t group;
    if (icash_text_trimmed(text).len == 0) return true;
    while (icash_text_next_part(&rest, &part)) {
        if (!icash_text_digits(icash_text_trimmed(part), &group) || group == 0) return false;
        if (group > ICASH_PARSE_MENU_GROUP_ID_MAX) return false;
        if (row->ids < POS_ITEM_GROUPS) row->groups[row->ids] = group;
        if (row->ids < UINT32_MAX) row->ids++;
    }
    return true;
}

static bool group_ids(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    core_str_t text;
    if (kind == JP_NULL) return true;
    if (kind == JP_NUMBER) {
        row->ids = 1;
        return icash_parse_menu_value_u32(reader, kind, false, &row->groups[0]) &&
               row->groups[0] <= ICASH_PARSE_MENU_GROUP_ID_MAX;
    }
    return icash_parse_menu_value_string(reader, kind, &text) && group_list(text, row);
}

static void take_part(core_str_t part, menu_item_names *names, uint32_t slot) {
    if (!icash_text_copy_cut(part, names->part[slot], POS_NAME_BYTES, &names->part_cut[slot])) {
        names->part[slot][0] = 0;
    }
}

static void group_names(const menu_reader *reader, jpull_kind_t kind, menu_item_names *names) {
    core_str_t text, rest, part;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return;
    if (!icash_text_copy_cut(text, names->whole, POS_NAME_BYTES, &names->whole_cut)) names->whole[0] = 0;
    rest = text;
    while (icash_text_next_part(&rest, &part)) {
        uint32_t slot = names->parts;
        if (slot < POS_ITEM_GROUPS) take_part(icash_text_lead_trimmed(part), names, slot);
        if (names->parts < UINT32_MAX) names->parts++;
    }
}

static bool item_name(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    row->name_ok = icash_text_copy_cut(text, row->name, POS_NAME_BYTES, &row->name_cut);
    return true;
}

static bool item_id(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    row->pos_id_ok = icash_parse_menu_value_u32(reader, kind, false, &row->pos_id);
    return row->pos_id_ok;
}

static bool text_value(const menu_reader *reader, menu_item_row *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case KEY_INV: return inv_value(reader, kind, row);
    case KEY_GROUP_IDS: return group_ids(reader, kind, row);
    case KEY_GROUP_NAMES: group_names(reader, kind, &row->names); return true;
    default: return item_name(reader, kind, row);
    }
}

static bool item_value(const menu_reader *reader, menu_item_row *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case KEY_ID: return item_id(reader, kind, row);
    case KEY_STATUS: return item_status(reader, kind, &row->status);
    case KEY_FORBID: return flag_value(reader, kind, &row->forbid);
    case KEY_PRICE: return icash_parse_menu_value_cents(reader, kind, &row->price_cents);
    case KEY_TAX: return icash_parse_menu_value_u32(reader, kind, true, &row->tax_group);
    case KEY_UNIT: return icash_parse_menu_value_u32(reader, kind, true, &row->unit);
    default: return text_value(reader, row, key, kind);
    }
}

static void item_field(menu_run *run, uint8_t key, jpull_kind_t kind) {
    if (item_value(&run->reader, &run->item, key, kind)) run->item.have |= 1u << key;
    else run->item.bad = true;
}

static bool group_put_before(menu_order *order, uint32_t group) {
    for (uint32_t index = 0; index < order->put_count; index++) {
        if (order->put_groups[index] == group) return true;
    }
    if (order->put_count < ICASH_PARSE_MENU_GROUPS_PUT_CAP) order->put_groups[order->put_count++] = group;
    return false;
}

static bool group_name_of(const menu_item_row *row, uint32_t index, const char **name, bool *cut) {
    if (row->ids == 1) {
        *name = row->names.whole;
        *cut = row->names.whole_cut;
    } else if (row->names.parts == row->ids) {
        *name = row->names.part[index];
        *cut = row->names.part_cut[index];
    } else {
        return false;
    }
    return (*name)[0] != 0;
}

static uint32_t new_groups(menu_order *order, const menu_item_row *row, uint32_t slots[POS_ITEM_GROUPS]) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < row->ids && index < POS_ITEM_GROUPS; index++) {
        const char *name;
        bool cut;
        if (!group_name_of(row, index, &name, &cut) || group_put_before(order, row->groups[index])) continue;
        slots[count++] = index;
    }
    return count;
}

static void group_put_of(const menu_item_row *row, uint32_t slot, pos_group *put) {
    const char *name = "";
    bool cut = false;
    (void)group_name_of(row, slot, &name, &cut);
    memset(put, 0, sizeof *put);
    put->group = row->groups[slot];
    put->flags = cut ? POS_FLAG_NAME_CUT : 0;
    memcpy(put->name, name, sizeof put->name);
}

typedef struct row_plan {
    pos_put_item put;
    pos_put_name name;
    uint32_t needs[MENU_KINDS];
    uint32_t slots[POS_ITEM_GROUPS];
    uint32_t groups;
    bool told[POS_ITEM_GROUPS];
} row_plan;

static bool put_groups(menu_run *run, const row_plan *plan) {
    bool issued = true;
    for (uint32_t index = 0; index < plan->groups && issued; index++) {
        pos_group group;
        group_put_of(&run->item, plan->slots[index], &group);
        run->quiet = plan->told[index];
        issued = icash_parse_menu_issue(run, MENU_KIND_PUT_GROUP, &group);
    }
    run->quiet = false;
    return issued;
}

static void plan_groups(menu_run *run, row_plan *plan) {
    plan->groups = new_groups(&run->order, &run->item, plan->slots);
    for (uint32_t index = 0; index < plan->groups; index++) {
        pos_group group;
        group_put_of(&run->item, plan->slots[index], &group);
        plan->told[index] = icash_seen_group_told(&run->seen, &group);
        if (!plan->told[index]) plan->needs[MENU_KIND_PUT_GROUP]++;
    }
}

static void item_put_of(const menu_item_row *row, uint32_t prev, pos_put_item *put) {
    put->pos_id = row->pos_id;
    put->prev_pos_id = prev;
    put->price_cents = icash_parse_menu_clamp(row->price_cents);
    put->tax_group = row->tax_group;
    put->unit = row->unit;
    memcpy(put->groups, row->groups, sizeof put->groups);
    put->n_groups = (uint8_t)(row->ids < POS_ITEM_GROUPS ? row->ids : POS_ITEM_GROUPS);
    put->status = row->status;
    put->forbid = row->forbid;
    put->flags = (uint8_t)(row->inv_cut ? POS_FLAG_INV_CUT : 0);
    if (row->ids > POS_ITEM_GROUPS) put->flags |= POS_FLAG_GROUPS_CUT;
    memcpy(put->inv, row->inv, sizeof put->inv);
}

static void name_put_of(const menu_item_row *row, pos_put_name *put) {
    put->pos_id = row->pos_id;
    put->flags = row->name_cut ? POS_FLAG_NAME_CUT : 0;
    memcpy(put->name, row->name, sizeof put->name);
}

static bool put_item(menu_run *run, const pos_put_item *put, uint32_t copies) {
    if (!icash_parse_menu_issue(run, MENU_KIND_PUT_ITEM, put)) return false;
    for (uint32_t copy = 1; copy < copies; copy++) {
        if (!icash_parse_menu_issue_again(run, MENU_KIND_PUT_ITEM, put)) return false;
    }
    return true;
}

static bool put_name(menu_run *run, const pos_put_name *put) {
    if (!run->item.name_ok) {
        run->done.skipped++;
        return true;
    }
    return icash_parse_menu_issue(run, MENU_KIND_PUT_ITEM_NAME, put);
}

static bool unchanged(const menu_run *run, const pos_put_item *put, const pos_put_name *name) {
    uint32_t listed = run->survey.total_ok != 0 ? run->survey.total : UINT32_MAX;
    return !run->order.unsorted && icash_seen_open(&run->seen, listed) && icash_seen_same(&run->seen, put, run->item.name_ok ? name : NULL);
}

static void plan_row(menu_run *run, uint32_t prev, row_plan *plan) {
    bool same;
    memset(plan, 0, sizeof *plan);
    item_put_of(&run->item, prev, &plan->put);
    name_put_of(&run->item, &plan->name);
    same = unchanged(run, &plan->put, &plan->name);
    plan_groups(run, plan);
    plan->needs[MENU_KIND_PUT_ITEM] = same ? 0 : icash_seen_copies(&run->seen, &plan->put);
    plan->needs[MENU_KIND_PUT_ITEM_NAME] = run->item.name_ok && !same ? 1 : 0;
}

static bool row_puts(menu_run *run, const row_plan *plan) {
    bool put;
    if (!put_groups(run, plan)) return false;
    run->quiet = plan->needs[MENU_KIND_PUT_ITEM] == 0;
    put = put_item(run, &plan->put, plan->needs[MENU_KIND_PUT_ITEM]) && put_name(run, &plan->name);
    run->quiet = false;
    return put;
}

static bool item_valid(const menu_item_row *row, bool repeated) {
    return !repeated && !row->bad && (row->have & REQUIRED) == REQUIRED;
}

static uint8_t item_end(menu_run *run, bool repeated) {
    menu_mark mark = icash_parse_menu_mark(&run->order);
    uint32_t prev = run->item.pos_id_ok ? icash_parse_menu_note_id(&run->order, run->item.pos_id) : 0;
    row_plan plan;
    if (!item_valid(&run->item, repeated)) {
        run->done.skipped++;
        return MENU_ROW_GO_ON;
    }
    plan_row(run, prev, &plan);
    if (!icash_parse_menu_room(run, plan.needs)) {
        icash_parse_menu_back_to(&run->order, &mark);
        return MENU_ROW_STOP;
    }
    run->done.put++;
    return row_puts(run, &plan) ? MENU_ROW_GO_ON : MENU_ROW_FAIL;
}

static const menu_fields item_fields = {item_keys, KEY_COUNT, false, item_field, item_end};

static uint8_t page_end(menu_run *run) {
    pos_pull_complete complete;
    uint8_t page = icash_parse_menu_page_of(run);
    if (page == MENU_PAGE_EMPTY_EARLY) return MENU_SLICE_MALFORMED;
    if (page == MENU_PAGE_MORE) return MENU_SLICE_DONE;
    run->done.flags |= ICASH_DONE_END;
    memset(&complete, 0, sizeof complete);
    complete.last_pos_id = run->order.largest;
    complete.count = page == MENU_PAGE_COMPLETE ? icash_parse_menu_listed_count(run) : 0;
    if (!icash_parse_menu_issue(run, MENU_KIND_PULL_COMPLETE, &complete)) return MENU_SLICE_MALFORMED;
    return MENU_SLICE_DONE;
}

uint8_t icash_parse_menu_items(menu_run *run) {
    run->order.prev = run->arg.prev_id;
    run->order.largest = run->arg.prev_id;
    run->order.unsorted = (run->arg.flags & ICASH_ARG_UNSORTED) != 0;
    if (!icash_parse_menu_walk_rows(run, &item_fields)) return MENU_SLICE_MALFORMED;
    run->done.last_id = run->order.prev;
    if (run->order.unsorted) run->done.flags |= ICASH_DONE_UNSORTED;
    return run->stopped ? MENU_SLICE_MORE : page_end(run);
}
