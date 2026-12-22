#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/venue/club_venue.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { IMAGE_FUZZ_ROOM = 300, IMAGE_FUZZ_SHAPES = 4, IMAGE_FUZZ_SCHEME = 8, IMAGE_FUZZ_LEAST = 9, IMAGE_FUZZ_MOST = 256 };

static char image_fuzz_value[IMAGE_FUZZ_ROOM];

static size_t image_fuzz_shape(const uint8_t *data, size_t size) {
    static const char *const starts[IMAGE_FUZZ_SHAPES] = {"https://", "http://", "https://a", ""};
    const char *start = size > 0 ? starts[data[0] % IMAGE_FUZZ_SHAPES] : "";
    size_t used = strlen(start);
    size_t repeat = size > 1 ? data[1] : 0;
    memcpy(image_fuzz_value, start, used);
    for (size_t index = 0; index < repeat && used < IMAGE_FUZZ_ROOM; index++) image_fuzz_value[used++] = 'b';
    for (size_t index = 2; index < size && used < IMAGE_FUZZ_ROOM; index++) image_fuzz_value[used++] = (char)data[index];
    return used;
}

static bool image_fuzz_model(size_t length) {
    if (length < IMAGE_FUZZ_LEAST || length > IMAGE_FUZZ_MOST) return false;
    if (memcmp(image_fuzz_value, "https://", IMAGE_FUZZ_SCHEME) != 0) return false;
    if (strchr("/:?#", image_fuzz_value[IMAGE_FUZZ_SCHEME]) != NULL) return false;
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)image_fuzz_value[index];
        if (byte < 0x21u || byte > 0x7Eu || byte == '?' || byte == '#') return false;
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static club_venue_image image;
    static club_venue_image expected;
    size_t length = image_fuzz_shape(data, size);
    club_venue_refusal refusal = club_venue_image_base((core_str_t){image_fuzz_value, length}, &image);
    bool accepted = length == 0 || image_fuzz_model(length);
    if ((refusal.rule == VENUE_OK) != accepted || refusal.key != VENUE_KEY_IMAGE_BASE) abort();
    memset(&expected, 0, sizeof expected);
    if (accepted) {
        expected.fixed.url_len = (uint16_t)length;
        memcpy(expected.url, image_fuzz_value, length);
    }
    if (memcmp(&image, &expected, sizeof image) != 0) abort();
    return 0;
}
