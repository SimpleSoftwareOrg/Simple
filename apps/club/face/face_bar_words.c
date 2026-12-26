#include "apps/club/face/face_bar_words.h"

const pageblocks_words face_words_categories[1] = {
    {.name = "The menu", .area = "the menu", .calm = "The menu has no groups yet.", .one = "group", .many = "groups"},
};

const pageblocks_words face_words_products[2] = {
    {.name = "This group", .area = "the menu", .calm = "This group is not on the menu."},
    {.name = "What is on sale", .area = "the menu", .calm = "Nothing of this group is on sale now.", .one = "product", .many = "products"},
};

const pageblocks_words face_words_product[2] = {
    {.name = "This product", .area = "the menu", .calm = "This product is not on the menu."},
    {.name = "Its recipe", .area = "the recipes", .calm = "No recipe is known for it."},
};

const pageblocks_words face_words_till_changes[2] = {
    {.name = "Groups that wait for the till", .area = "the menu", .calm = "The till has every group.", .one = "group", .many = "groups"},
    {.name = "What waits for the till", .area = "the menu", .calm = "The till has every change.", .one = "change", .many = "changes"},
};
