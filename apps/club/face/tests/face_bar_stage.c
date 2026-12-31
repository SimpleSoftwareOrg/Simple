#include "apps/club/face/tests/face_bar_stage.h"

#include <string.h>

#include "systems/trade/recipes/catalog/recipes_catalog.h"

static items_menu bar_menu;
static recipes_book bar_recipes;

static bool bar_folded(const ev_selector *selector, void *state, const ev_head *head, const void *payload) {
    bool folded = false;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind != head->kind) continue;
        fold->fold(state, head, payload);
        folded = true;
    }
    return folded;
}

static bool bar_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_head head = {.len = bytes, .kind = kind, .seq = 1};
    uint32_t before = bar_menu.n_unapplied;
    return bar_folded(&items_module.selectors[0], &bar_menu, &head, payload) && bar_menu.n_unapplied == before;
}

bool face_bar_stage_begin(face_day_stage *stage, invented_words words) {
    memset(&bar_menu, 0, sizeof bar_menu);
    memset(&bar_recipes, 0, sizeof bar_recipes);
    stage->menu = &bar_menu;
    stage->recipes = &bar_recipes;
    return words == INVENTED_EMPTY || (invented_menu_fill(words, &bar_menu) && invented_recipes_fill(words, &bar_recipes));
}

bool face_bar_stage_ask(uint32_t pos_id, uint8_t mask, uint8_t forbid) {
    pos_change_set asked = {.change = BAR_STAGE_CHANGE, .rev = 1, .key = items_key_of_pos_id(&bar_menu, pos_id), .price_cents = BAR_STAGE_ASKED_CENTS,
                            .kind = POS_CHANGE_UPDATE, .mask = mask, .forbid = forbid};
    return asked.key != 0 && bar_fold(POS_CHANGE_SET, &asked, sizeof asked);
}

bool face_bar_stage_applied(uint32_t key, uint32_t change, uint32_t pos_id) {
    pos_change_applied applied = {.change = change, .rev = 1, .key = key, .pos_id = pos_id, .outcome = POS_APPLIED_DONE};
    return bar_fold(POS_CHANGE_APPLIED, &applied, sizeof applied);
}

bool face_bar_stage_refused(const char *reason) {
    pos_failure failed = {.change = BAR_STAGE_CHANGE, .rev = 1};
    size_t bytes = strlen(reason);
    memcpy(failed.reason, reason, bytes < sizeof failed.reason ? bytes : sizeof failed.reason);
    return bar_fold(POS_CHANGE_FAILED, &failed, sizeof failed);
}

bool face_bar_stage_gone(uint32_t pos_id) {
    pos_key gone = {.key = items_key_of_pos_id(&bar_menu, pos_id)};
    return gone.key != 0 && bar_fold(POS_ITEM_GONE, &gone, sizeof gone);
}

bool face_bar_stage_item(uint32_t key, uint32_t pos_id, const char *name) {
    pos_item_set item = {.key = key, .pos_id = pos_id, .price_cents = BAR_STAGE_ASKED_CENTS, .groups = {INVENTED_MENU_CAT_LONG},
                         .tax_group = INVENTED_MENU_TAX_GROUP, .unit = INVENTED_MENU_UNIT_PIECE, .n_groups = 1, .status = POS_STATUS_NORMAL};
    pos_item_named named = {.key = key};
    memcpy(named.name, name, strlen(name));
    return bar_fold(POS_ITEM_SET, &item, sizeof item) && bar_fold(POS_ITEM_NAMED, &named, sizeof named);
}

bool face_bar_stage_new_for(uint32_t key, const char *name, int32_t cents) {
    pos_change_set asked = {.change = BAR_STAGE_NEW + key, .rev = 1, .key = key, .price_cents = cents, .group = INVENTED_MENU_CAT_LONG,
                            .tax_group = INVENTED_MENU_TAX_GROUP, .unit = INVENTED_MENU_UNIT_PIECE, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL};
    pos_change_named named = {.change = BAR_STAGE_NEW + key};
    memcpy(named.name, name, strlen(name));
    return bar_fold(POS_CHANGE_SET, &asked, sizeof asked) && bar_fold(POS_CHANGE_NAMED, &named, sizeof named);
}

bool face_bar_stage_new(uint32_t key, const char *name) {
    return face_bar_stage_new_for(key, name, BAR_STAGE_ASKED_CENTS);
}

bool face_bar_stage_new_refused(uint32_t key) {
    const pos_failure failed = {.change = BAR_STAGE_NEW + key, .rev = 1, .reason = "Locked by the till"};
    return bar_fold(POS_CHANGE_FAILED, &failed, sizeof failed);
}

bool face_bar_stage_group_ask(uint32_t group, uint8_t mask, const char *name) {
    pos_category_change_set asked = {.change = BAR_STAGE_CHANGE, .rev = 1, .group = group, .order = BAR_STAGE_CHANGE, .mask = mask,
                                     .kind = items_group_is_local(group) ? POS_CHANGE_ADD : POS_CHANGE_UPDATE};
    memcpy(asked.name, name, strlen(name));
    return bar_fold(POS_CATEGORY_CHANGE_SET, &asked, sizeof asked);
}

bool face_bar_stage_group_refused(void) {
    const pos_failure failed = {.change = BAR_STAGE_CHANGE, .rev = 1, .reason = "Locked by the till"};
    return bar_fold(POS_CATEGORY_FAILED, &failed, sizeof failed);
}

bool face_bar_stage_recipe(uint32_t pos_id, int32_t units) {
    const recipes_recipe_set recipe = {.product = pos_id, .count = 1};
    const recipes_part part = {.stock = INVENTED_STOCK_GIN, .amount_milli = units * BAR_STAGE_UNIT};
    unsigned char payload[sizeof recipe + sizeof part];
    const ev_head head = {.len = sizeof payload, .kind = RECIPES_RECIPE_SET, .seq = 1};
    uint32_t before = bar_recipes.refused + bar_recipes.recipes_full;
    memcpy(payload, &recipe, sizeof recipe);
    memcpy(payload + sizeof recipe, &part, sizeof part);
    return bar_folded(&recipes_keep_module.selectors[0], &bar_recipes, &head, payload) && bar_recipes.refused + bar_recipes.recipes_full == before;
}
