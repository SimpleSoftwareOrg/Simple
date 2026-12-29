#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

typedef struct recipes_ask_user {
    const recipes_book *book;
    uint32_t product;
    uint32_t stock;
    int64_t amount_milli;
} recipes_ask_user;

static void recipes_ask_users_row(rows *builder, const recipes_ask_user *user) {
    recipes_ask_page_row(builder, user->book, user->product, "user");
    recipes_ask_page_amount(builder, user->book, user->stock, user->amount_milli);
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
}
