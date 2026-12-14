#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool holds_at(const uint8_t *data, size_t size, size_t offset, const char *magic) {
    size_t len = strlen(magic);
    return size >= offset + len && memcmp(data + offset, magic, len) == 0;
}

static media_type model_type(const uint8_t *data, size_t size) {
    if (holds_at(data, size, 0, "\xFF\xD8\xFF")) return MEDIA_TYPE_JPEG;
    if (holds_at(data, size, 0, "\x89PNG\r\n\x1A\n")) return MEDIA_TYPE_PNG;
    if (holds_at(data, size, 0, "RIFF") && holds_at(data, size, 8, "WEBP")) return MEDIA_TYPE_WEBP;
    if (holds_at(data, size, 4, "ftyp")) return MEDIA_TYPE_MP4;
    if (holds_at(data, size, 0, "\x1A\x45\xDF\xA3")) return MEDIA_TYPE_WEBM;
    return MEDIA_TYPE_UNKNOWN;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    media_type type = media_sniff(data, size);
    require(type == model_type(data, size));
    require(!(media_type_is_image(type) && media_type_is_video(type)));
    require((type == MEDIA_TYPE_UNKNOWN) == !(media_type_is_image(type) || media_type_is_video(type)));
    return 0;
}
