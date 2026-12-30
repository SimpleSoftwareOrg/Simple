#include <string.h>

#include "systems/money/pos/view_categories/tests/view_categories_model.h"

static const char vcm_back_office[] = "a person can delete it in the POS back office (Стоки, Артикулни групи).";

static void vcm_info_line(vcm_model *model, const items_category_info *info) {
    vcm_words(model, "\n");
    vcm_category_line(model, info);
}

static size_t vcm_products_in(vcm_model *model, uint32_t group) {
    items_query query = {.group = group, .include_retired = true, .search = {NULL, 0}};
    size_t count = items_list(model->input.menu, &query, model->ids, POS_ITEMS_CAP);
    size_t kept = 0;
    items_view shown;
    for (size_t index = 0; index < count; index++) {
        if (items_item_view(model->input.menu, model->ids[index], &shown) && shown.sale != ITEMS_SALE_GONE) {
            model->ids[kept] = model->ids[index];
            kept++;
        }
    }
    return kept;
}

static void vcm_key_lines(vcm_model *model, size_t count, size_t *stop) {
    for (size_t index = 0; index < count; index++) {
        size_t mark = model->used;
        vcm_words(model, "\n");
        vcm_key_line(model, model->ids[index]);
        if (vcm_fits(model, count - index - 1u)) continue;
        model->used = mark;
        *stop = index;
        return;
    }
    *stop = count;
}

static void vcm_holding_head(vcm_model *model, const items_category_info *info) {
    uint64_t held = (uint64_t)info->on_sale + info->retired + info->deleted;
    vcm_words(model, "Refused: the POS does not let this server delete categories; ");
    vcm_label(model, info);
    vcm_words(model, " still holds ");
    vcm_number(model, held);
    vcm_words(model, held == 1u ? " product" : " products");
    vcm_words(model, ". Move them to another category with update_product, then ");
    vcm_words(model, vcm_back_office);
    vcm_info_line(model, info);
}

static void vcm_holding(vcm_model *model, const items_category_info *info) {
    size_t count = vcm_products_in(model, info->group);
    size_t stop = 0;
    vcm_holding_head(model, info);
    vcm_key_lines(model, count, &stop);
    if (stop >= count) return;
    vcm_words(model, "\n");
    vcm_number(model, count - stop);
    vcm_words(model, " more not shown; list_products with category ");
    vcm_category_id(model, info->group);
    vcm_words(model, " and include_retired shows them.");
}

static void vcm_removable_words(vcm_model *model, const items_category_info *info, const char *words) {
    vcm_words(model, words);
    vcm_words(model, vcm_back_office);
    vcm_info_line(model, info);
}

void vcm_not_removable(vcm_model *model) {
    items_category_info info;
    uint8_t reason = model->input.answered->reason;
    if (!items_category_describe(model->input.menu, model->input.answered->group, &info)) return;
    if (reason == POS_REMOVE_GONE) {
        vcm_words(model, "Refused: category ");
        vcm_category_id(model, info.group);
        vcm_words(model, " is gone from the POS.");
    } else if (reason == POS_REMOVE_WAITING_ADD) {
        vcm_words(model, "Refused: ");
        vcm_label(model, &info);
        vcm_removable_words(model, &info, " is still waiting to be added to the POS and cannot be withdrawn now; once it is on the POS, ");
    } else if (reason == POS_REMOVE_EMPTY) {
        vcm_words(model, "Refused: the POS does not let this server delete categories; ");
        vcm_label(model, &info);
        vcm_removable_words(model, &info, " holds no products, so ");
    } else {
        vcm_holding(model, &info);
    }
}

static size_t vcm_waiting_for(vcm_model *model, uint32_t group) {
    size_t count = items_changes(model->input.menu, model->ids, POS_CHANGES_CAP);
    size_t kept = 0;
    items_change_info change;
    for (size_t index = 0; index < count; index++) {
        if (items_change_get(model->input.menu, model->ids[index], &change) && change.group == group) {
            model->ids[kept] = change.key;
            kept++;
        }
    }
    return kept;
}

static void vcm_in_use_target(vcm_model *model, uint32_t group) {
    items_category_info info;
    if (items_category_describe(model->input.menu, group, &info)) {
        vcm_label(model, &info);
        return;
    }
    vcm_words(model, "category ");
    vcm_category_id(model, group);
}

void vcm_in_use(vcm_model *model) {
    uint32_t group = model->input.answered->group;
    size_t count = vcm_waiting_for(model, group);
    size_t stop = 0;
    vcm_words(model, "Refused: ");
    vcm_number(model, count);
    vcm_words(model, count == 1u ? " product waits" : " products wait");
    vcm_words(model, " to go into ");
    vcm_in_use_target(model, group);
    vcm_words(model, "; give them another category with update_product, or remove them with remove_product, first.");
    vcm_key_lines(model, count, &stop);
    if (stop >= count) return;
    vcm_words(model, "\n");
    vcm_number(model, count - stop);
    vcm_words(model, " more not shown; get_product_change lists them.");
}
