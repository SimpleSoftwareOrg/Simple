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

static media_type model_brand(const uint8_t *data, size_t size) {
    static const char videos[] = "isom iso2 iso3 iso4 iso5 iso6 mp41 mp42 avc1 M4V  MSNV 3gp4 3gp5 ";
    if (holds_at(data, size, 8, "qt  ")) return MEDIA_TYPE_QUICKTIME;
    for (size_t place = 0; size >= 12 && place + 5 < sizeof videos; place += 5) {
        if (memcmp(data + 8, videos + place, 4) == 0) return MEDIA_TYPE_MP4;
    }
    return MEDIA_TYPE_UNKNOWN;
}

static media_type model_type(const uint8_t *data, size_t size) {
    if (holds_at(data, size, 0, "\xFF\xD8\xFF")) return MEDIA_TYPE_JPEG;
    if (holds_at(data, size, 0, "\x89PNG\r\n\x1A\n")) return MEDIA_TYPE_PNG;
    if (holds_at(data, size, 0, "RIFF") && holds_at(data, size, 8, "WEBP")) return MEDIA_TYPE_WEBP;
    if (holds_at(data, size, 0, "\x1A\x45\xDF\xA3")) return MEDIA_TYPE_WEBM;
    if (holds_at(data, size, 4, "ftyp")) return model_brand(data, size);
    return MEDIA_TYPE_UNKNOWN;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    media_type type = media_sniff(data, size);
    require(type == model_type(data, size));
    require(!(media_type_is_image(type) && media_type_is_video(type)));
    require((type == MEDIA_TYPE_UNKNOWN) == !(media_type_is_image(type) || media_type_is_video(type)));
    return 0;
}
