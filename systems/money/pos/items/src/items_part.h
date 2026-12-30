#ifndef SYSTEMS_MONEY_POS_ITEMS_SRC_ITEMS_PART_H
#define SYSTEMS_MONEY_POS_ITEMS_SRC_ITEMS_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/pos/items/items.h"

enum {
    ITEMS_MISSING = 0x40000000,
    ITEMS_ACCEPTED = 0,
    ITEMS_FIELD_UNCOVERED = 16,
    ITEMS_PUT_FLAGS = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT,
    ITEMS_CATEGORY_PUT_FLAGS = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT
};

typedef struct items_reply {
    const items_menu *menu;
    uint16_t command;
    ev_out *out;
} items_reply;

typedef struct items_sorted {
    const items_menu *menu;
    uint32_t *slots;
    bool by_group;
} items_sorted;

__attribute__((warn_unused_result)) uint32_t items_up(uint32_t count);
__attribute__((warn_unused_result)) uint32_t items_down(uint32_t count);
__attribute__((warn_unused_result)) uint32_t items_past(uint32_t next, uint32_t used);

__attribute__((warn_unused_result)) uint32_t items_item_at(const items_menu *menu, uint32_t key);
__attribute__((warn_unused_result)) uint32_t items_item_at_pos_id(const items_menu *menu, uint32_t pos_id);
__attribute__((warn_unused_result)) uint32_t items_change_at(const items_menu *menu, uint32_t change);
__attribute__((warn_unused_result)) uint32_t items_change_at_key(const items_menu *menu, uint32_t key);
__attribute__((warn_unused_result)) uint32_t items_group_at(const items_menu *menu, uint32_t group);
__attribute__((warn_unused_result)) uint32_t items_first_key(const items_menu *menu);
__attribute__((warn_unused_result)) bool items_item_room(const items_menu *menu, uint32_t *evict);
__attribute__((warn_unused_result)) uint32_t items_evictable_group(const items_menu *menu);
__attribute__((warn_unused_result)) uint32_t items_default_source(const items_menu *menu, uint32_t group);
__attribute__((warn_unused_result)) bool items_item_has_group(const items_item *item, uint32_t group);
__attribute__((warn_unused_result)) bool items_waiting_covers(const items_menu *menu, uint32_t key, uint32_t field);

__attribute__((warn_unused_result)) bool items_all_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) core_str_t items_text(const char *text, size_t bytes);
__attribute__((warn_unused_result)) core_str_t items_empty_text(void);
__attribute__((warn_unused_result)) bool items_fold_contains(core_str_t hay, core_str_t needle);
__attribute__((warn_unused_result)) bool items_inv_equal(const char *left, const char *right);
void items_club_inv(uint32_t key, char *inv);
__attribute__((warn_unused_result)) int32_t items_text_order(core_str_t left, core_str_t right);

void items_view_at(const items_menu *menu, uint32_t slot, items_view *result);
void items_till_view_at(const items_menu *menu, uint32_t slot, items_view *result);
__attribute__((warn_unused_result)) bool items_view_has_group(const items_view *shown, uint32_t group);
__attribute__((warn_unused_result)) int32_t items_group_order(const items_menu *menu, uint32_t left, uint32_t right);
__attribute__((warn_unused_result)) size_t items_insert_sorted(items_sorted *sorted, size_t count, size_t cap, uint32_t slot);

__attribute__((warn_unused_result)) bool items_entry_is(const items_category_entry *entry, uint32_t flag);
__attribute__((warn_unused_result)) core_str_t items_category_name_at(const items_menu *menu, uint32_t slot);
__attribute__((warn_unused_result)) uint8_t items_category_name_flags_at(const items_menu *menu, uint32_t slot);
__attribute__((warn_unused_result)) int32_t items_category_order_at(const items_menu *menu, uint32_t slot, bool *known);
__attribute__((warn_unused_result)) uint32_t items_category_at_change(const items_menu *menu, uint32_t change);
void items_category_freed(items_menu *menu, uint32_t slot);

__attribute__((warn_unused_result)) pos_rejected items_refusal(const items_reply *reply, uint8_t reason);
void items_refuse(const items_reply *reply, const pos_rejected *rejected);
void items_emit_gone_run(const items_reply *reply, uint32_t above, uint32_t through, uint32_t most);

void items_put_item(const items_reply *reply, const pos_put_item *put);
void items_put_name(const items_reply *reply, const pos_put_name *put);
void items_put_group(const items_reply *reply, const pos_group *put);

#endif
