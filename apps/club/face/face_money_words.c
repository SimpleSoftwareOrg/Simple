#include "apps/club/face/face_money_words.h"

#include <string.h>

const pageblocks_words face_words_money_night[1] = {
    {.name = "The money of this night", .area = "the money", .calm = "Nothing is known about the money of this night."}};

static const pageblocks_words money_bar_words[1] = {
    {.name = "What the bar sold", .area = "the money", .calm = "Nothing is known about the bar of this night."}};

static const pageblocks_words money_door_words[1] = {
    {.name = "The tickets of this night", .area = "the money", .calm = "Nothing is known about the tickets of this night."}};

const pageblocks_words *face_money_words_of(const char *block) {
    if (strcmp(block, "night_money") == 0) return face_words_money_night;
    if (strcmp(block, "night_bar") == 0) return money_bar_words;
    return strcmp(block, "night_door") == 0 ? money_door_words : NULL;
}
