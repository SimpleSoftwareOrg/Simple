#include <string.h>

#include "systems/posting/shared/posting_pictures/posting_pictures.h"

size_t posting_pictures_name_bytes(const char slot[POSTING_PICTURES_NAME_BYTES]) {
    size_t used = 0;
    while (used < POSTING_PICTURES_NAME_BYTES && slot[used] != 0) used += 1u;
    return used;
}

static uint16_t pictures_number(const char *image, size_t offset) {
    uint16_t number = 0;
    memcpy(&number, image + offset, sizeof number);
    return number;
}

static bool pictures_named(const char *image, core_str_t name) {
    uint8_t name_bytes = 0;
    memcpy(&name_bytes, image + offsetof(posting_pictures_image, var_len), sizeof name_bytes);
    if (name.len == 0 || name_bytes != name.len || name.len > POSTING_PICTURES_NAME_BYTES) return false;
    return memcmp(image + offsetof(posting_pictures_image, variant), name.ptr, name.len) == 0;
}

core_str_t posting_pictures_pick(posting_pictures_list list, core_str_t name) {
    const char *images = list.images;
    const char *best = NULL;
    core_str_t address = {NULL, 0};
    for (size_t index = 0; images != NULL && index < list.count; index++) {
        const char *image = images + index * POSTING_PICTURES_IMAGE_BYTES;
        uint16_t order = pictures_number(image, offsetof(posting_pictures_image, order));
        if (!pictures_named(image, name)) continue;
        if (best == NULL || order < pictures_number(best, offsetof(posting_pictures_image, order))) best = image;
    }
    if (best == NULL) return address;
    address.len = pictures_number(best, offsetof(posting_pictures_image, url_len));
    if (address.len > POSTING_PICTURES_ADDRESS_MAX) return (core_str_t){NULL, 0};
    address.ptr = best + offsetof(posting_pictures_image, url);
    return address;
}

void posting_pictures_addresses(posting_pictures_list list, const char names[POSTING_PICTURES_NAMES_BYTES], uint8_t name_count,
                                core_str_t urls[POSTING_PICTURES_PER_POST]) {
    for (size_t index = 0; index < POSTING_PICTURES_PER_POST; index++) {
        const char *slot = names + index * POSTING_PICTURES_NAME_BYTES;
        urls[index] = (core_str_t){NULL, 0};
        if (name_count > POSTING_PICTURES_PER_POST || index >= name_count) continue;
        urls[index] = posting_pictures_pick(list, (core_str_t){.ptr = slot, .len = posting_pictures_name_bytes(slot)});
    }
}

uint8_t posting_pictures_ready(posting_pictures_list list, const char names[POSTING_PICTURES_NAMES_BYTES], uint8_t name_count,
                               core_str_t base) {
    core_str_t urls[POSTING_PICTURES_PER_POST];
    uint8_t ready = 0;
    posting_pictures_addresses(list, names, name_count, urls);
    for (size_t index = 0; index < POSTING_PICTURES_PER_POST; index++) {
        if (posting_pictures_under_base(base, urls[index])) ready += 1u;
    }
    return ready;
}

bool posting_pictures_would_change(posting_pictures_list list, const char names[POSTING_PICTURES_NAMES_BYTES], uint8_t name_count,
                                   const posting_pictures_change *change) {
    posting_pictures_list next = {.images = change->images, .count = change->count};
    core_str_t held[POSTING_PICTURES_PER_POST];
    core_str_t given[POSTING_PICTURES_PER_POST];
    posting_pictures_addresses(list, names, name_count, held);
    posting_pictures_addresses(next, names, name_count, given);
    for (size_t index = 0; index < POSTING_PICTURES_PER_POST; index++) {
        if (held[index].len != given[index].len) return true;
        if (held[index].len > 0 && memcmp(held[index].ptr, given[index].ptr, held[index].len) != 0) return true;
    }
    return false;
}
