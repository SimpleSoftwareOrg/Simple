#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_pictures_book fuzz_book;
static pictures_kit_list fuzz_list;
static const char fuzz_no_images[EDITORIAL_IMAGES_BYTES];

static void pictures_need(bool holds) {
    if (!holds) abort();
}

static void pictures_fuzz_step(const uint8_t *data, size_t size) {
    posting_pictures_held held = {{0}};
    posting_pictures_change change;
    posting_pictures_why why;
    uint32_t slot;
    pictures_kit_one(&fuzz_list, data[0] % 3u, "https://media.example.test/a.jpg");
    for (size_t index = 1; index + 2 < size && index < 25; index += 3) {
        size_t offset = (((size_t)data[index] << 8) | data[index + 1]) % sizeof fuzz_list.bytes;
        fuzz_list.bytes[offset] = data[index + 2];
    }
    if (size > 1 && data[size - 1] < 64u) fuzz_list.len += data[size - 1];
    change = pictures_kit_change(&fuzz_list);
    why = posting_pictures_would_set(&fuzz_book, &change, &held);
    pictures_need(posting_pictures_set(&fuzz_book, &change, &held) == why);
    slot = posting_pictures_find(&fuzz_book, change.event_id);
    if (why != POSTING_PICTURES_OK) return;
    pictures_need(change.count == 0 ? slot == POSTING_PICTURES_ROWS : slot < POSTING_PICTURES_ROWS);
    pictures_need(!posting_pictures_would_change(posting_pictures_of(&fuzz_book, change.event_id), fuzz_no_images, 0,
                                                 &change));
}

static void pictures_fuzz_name(const uint8_t *data, size_t size) {
    char images[EDITORIAL_IMAGES_BYTES] = {0};
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    posting_pictures_list list = {.images = fuzz_book.rows[0].images, .count = fuzz_book.rows[0].count};
    size_t used = size < sizeof images ? size : sizeof images;
    memcpy(images, data, used);
    posting_pictures_addresses(list, images, data[0] % 6u, urls);
    for (size_t index = 0; index < EDITORIAL_IMAGES_MAX; index++) pictures_need(urls[index].len <= CALENDAR_IMAGE_URL_MAX);
    (void)posting_pictures_under_base((core_str_t){.ptr = images, .len = used / 2u},
                                      (core_str_t){.ptr = images + used / 2u, .len = used - used / 2u});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&fuzz_book, 0, sizeof fuzz_book);
    for (size_t offset = 0; offset < size; offset += 26) {
        size_t left = size - offset;
        pictures_fuzz_step(data + offset, left < 26 ? left : 26);
        pictures_fuzz_name(data + offset, left);
    }
    return 0;
}
