#include "apps/club/face/face_money_words.h"

#include <string.h>

const pageblocks_words face_words_money_night[1] = {
    {.name = "The money of this night", .area = "the money", .calm = "Nothing is known about the money of this night."}};

const pageblocks_words *face_money_words_of(const char *block) {
    return strcmp(block, "night_money") == 0 ? face_words_money_night : NULL;
}
