#include "apps/club/face/looks.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"

enum { BAR_THING_BYTES = 24 };

static const face_argument bar_group_arguments[] = {{.name = "group", .byte_limit = BAR_THING_BYTES, .kind = FACE_ARGUMENT_PICK}};
static const face_argument bar_category_arguments[] = {{.name = "category", .byte_limit = BAR_THING_BYTES, .kind = FACE_ARGUMENT_PICK, .required = true}};
static const face_argument bar_product_arguments[] = {{.name = "product", .byte_limit = BAR_THING_BYTES, .kind = FACE_ARGUMENT_PICK, .required = true}};

const face_look club_look_pos_list_categories = {
    .read = "pos.list_categories",
    .thing = &view_categories_page_table,
    .arguments = bar_group_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_pos_list_products = {
    .read = "pos.list_products",
    .thing = &view_products_page_table,
    .arguments = bar_category_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_pos_product = {
    .read = "pos.product",
    .thing = &view_products_page_table,
    .arguments = bar_product_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_pos_check_changes = {
    .read = "pos.check_changes",
    .thing = &view_products_waiting_table,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_pos_waiting_groups = {
    .read = "pos.waiting_groups",
    .thing = &view_categories_waiting_table,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_recipes_get = {
    .read = "recipes.get",
    .thing = &recipes_ask_page_table,
    .arguments = bar_product_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};
