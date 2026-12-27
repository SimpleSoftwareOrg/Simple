#include "apps/club/face/face_money_words.h"

#include <string.h>

const pageblocks_words face_words_money_night[1] = {
    {.name = "The money of this night", .area = "the money", .calm = "Nothing is known about the money of this night."}};
const pageblocks_words face_words_money_night_shifts[1] = {
    {.name = "The pay of the shifts", .area = "the money", .calm = "Nothing is known about the pay of this night."}};

const pageblocks_words *face_money_words_of(const char *block) {
    if (strcmp(block, "night_money") == 0) return face_words_money_night;
    return strcmp(block, "night_shifts_pay") == 0 ? face_words_money_night_shifts : NULL;
}
