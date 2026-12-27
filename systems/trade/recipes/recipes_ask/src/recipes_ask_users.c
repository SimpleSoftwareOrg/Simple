#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { RECIPES_ASK_USERS_MAX = 20, RECIPES_ASK_USERS_TEXT_BYTES = 128 };

typedef struct recipes_ask_user {
    const recipes_book *book;
    uint32_t product;
    uint32_t stock;
    int64_t amount_milli;
} recipes_ask_user;

static void recipes_ask_users_amount(rows *builder, const recipes_ask_user *user) {
    char text[RECIPES_ASK_USERS_TEXT_BYTES];
    core_buf_t words;
    if (!core_buf_init(&words, text, sizeof text)) return;
    recipes_ask_data_put_amount(&words, user->amount_milli);
    recipes_ask_data_put_unit(&words, recipes_book_pack(user->book, user->stock).unit, user->amount_milli);
    core_buf_put_str(&words, core_str_from_cstr(" in"));
    rows_text(builder, RECIPES_ASK_PART_KEY_AMOUNT, core_buf_str(&words));
}

static void recipes_ask_users_missing(rows *builder, uint32_t product) {
    char text[RECIPES_ASK_USERS_TEXT_BYTES];
    core_buf_t words;
    if (!core_buf_init(&words, text, sizeof text)) return;
    core_buf_put_str(&words, core_str_from_cstr("product "));
    core_buf_put_u64(&words, product);
    core_buf_put_str(&words, core_str_from_cstr(", not on the menu"));
    rows_text(builder, RECIPES_ASK_PART_KEY_NAME, core_buf_str(&words));
}

static void recipes_ask_users_name(rows *builder, const recipes_item *item, uint32_t product) {
    size_t bytes = 0;
    if (item == NULL) {
        recipes_ask_users_missing(builder, product);
        return;
    }
    bytes = recipes_ask_name_bytes(item->name);
    if (bytes == 0u) {
        rows_text(builder, RECIPES_ASK_PART_KEY_NAME, core_str_from_cstr("(no name)"));
        return;
    }
    rows_text_masked(builder, RECIPES_ASK_PART_KEY_NAME, (core_str_t){item->name, bytes}, ROWS_MASK_SPACE);
}

static void recipes_ask_users_row(rows *builder, const recipes_ask_user *user) {
    const recipes_item *item = recipes_book_item(user->book, user->product);
    rows_begin(builder, RECIPES_ASK_SHAPE_PAGE_PART);
    recipes_ask_data_id(builder, RECIPES_ASK_PART_KEY_ID, user->product);
    recipes_ask_data_open(builder, user->book, user->product);
    recipes_ask_users_amount(builder, user);
    recipes_ask_users_name(builder, item, user->product);
}

static void recipes_ask_users_more(rows *builder, uint32_t rest) {
    char text[RECIPES_ASK_USERS_TEXT_BYTES];
    core_buf_t words;
    if (!core_buf_init(&words, text, sizeof text)) return;
    core_buf_put_str(&words, core_str_from_cstr("and "));
    core_buf_put_u64(&words, rest);
    rows_begin(builder, RECIPES_ASK_SHAPE_PAGE_PART);
    rows_text(builder, RECIPES_ASK_PART_KEY_ID, core_str_from_cstr("more"));
    rows_text(builder, RECIPES_ASK_PART_KEY_AMOUNT, core_buf_str(&words));
    rows_text(builder, RECIPES_ASK_PART_KEY_NAME, core_str_from_cstr("more"));
}

static uint32_t recipes_ask_users_recipe(rows *builder, const recipes_ask_user *base, const trade_drain_recipe *recipe,
                                         uint32_t total) {
    uint32_t parts = recipe->count < RECIPES_PARTS_MAX ? recipe->count : RECIPES_PARTS_MAX;
    recipes_ask_user user = *base;
    user.product = recipe->product;
    for (uint32_t part = 0; part < parts; part++) {
        if (recipe->parts[part].stock != user.stock) continue;
        user.amount_milli = recipe->parts[part].amount_milli;
        if (total < RECIPES_ASK_USERS_MAX) recipes_ask_users_row(builder, &user);
        total++;
    }
    return total;
}

void recipes_ask_page_users(rows *builder, const recipes_book *book, uint32_t stock) {
    uint32_t count = book->recipe_count < RECIPES_KEEP_RECIPES ? book->recipe_count : RECIPES_KEEP_RECIPES;
    recipes_ask_user base = {.book = book, .stock = stock};
    uint32_t total = 0;
    for (uint32_t index = 0; index < count; index++) {
        total = recipes_ask_users_recipe(builder, &base, &book->recipes[index], total);
    }
    if (total > RECIPES_ASK_USERS_MAX) recipes_ask_users_more(builder, total - RECIPES_ASK_USERS_MAX);
}
