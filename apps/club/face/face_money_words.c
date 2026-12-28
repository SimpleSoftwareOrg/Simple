#include "apps/club/face/face_money_words.h"

#include <string.h>

const pageblocks_words face_words_money_night[1] = {
    {.name = "The money of this night", .area = "the money", .calm = "Nothing is known about the money of this night."}};

static const pageblocks_words money_bar_words[1] = {
    {.name = "What the bar sold", .area = "the money", .calm = "Nothing is known about the bar of this night."}};

static const pageblocks_words money_door_words[1] = {
    {.name = "The tickets of this night", .area = "the money", .calm = "Nothing is known about the tickets of this night."}};

static const pageblocks_words money_left_words[1] = {
    {.name = "What is left of this night", .area = "the money", .calm = "Nothing is known about what is left of this night."}};

static const pageblocks_words money_costs_words[1] = {
    {.name = "The costs of this night", .area = "the money", .calm = "Nothing is known about the costs of this night."}};

static const pageblocks_words money_tips_words[1] = {
    {.name = "The tips of this night", .area = "the money", .calm = "Nothing is known about the tips of this night."}};

static const pageblocks_words *money_costs_words_of(const char *block) {
    if (strcmp(block, "night_left") == 0) return money_left_words;
    if (strcmp(block, "night_costs") == 0) return money_costs_words;
    return strcmp(block, "night_tips") == 0 ? money_tips_words : NULL;
}

const pageblocks_words *face_money_words_of(const char *block) {
    if (strcmp(block, "night_money") == 0) return face_words_money_night;
    if (strcmp(block, "night_bar") == 0) return money_bar_words;
    return strcmp(block, "night_door") == 0 ? money_door_words : money_costs_words_of(block);
}
