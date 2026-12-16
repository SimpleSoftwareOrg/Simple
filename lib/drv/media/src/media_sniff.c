#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { BOX_AT = 4, WEBP_AT = 8, BRAND_AT = 8, BRAND_BYTES = 4 };

typedef struct media_magic {
    size_t offset;
    size_t len;
    const unsigned char *bytes;
} media_magic;

typedef struct media_signature {
    media_type type;
    media_magic first;
    media_magic second;
} media_signature;

static const unsigned char JPEG_MAGIC[] = {0xFF, 0xD8, 0xFF};
static const unsigned char PNG_MAGIC[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
static const unsigned char RIFF_MAGIC[] = {0x52, 0x49, 0x46, 0x46};
static const unsigned char WEBP_MAGIC[] = {0x57, 0x45, 0x42, 0x50};
static const unsigned char FTYP_MAGIC[] = {0x66, 0x74, 0x79, 0x70};
static const media_magic FILE_BOX = {BOX_AT, sizeof FTYP_MAGIC, FTYP_MAGIC};
static const unsigned char WEBM_MAGIC[] = {0x1A, 0x45, 0xDF, 0xA3};

static const media_signature SIGNATURES[] = {
    {MEDIA_TYPE_JPEG, {0, sizeof JPEG_MAGIC, JPEG_MAGIC}, {0, 0, NULL}},
    {MEDIA_TYPE_PNG, {0, sizeof PNG_MAGIC, PNG_MAGIC}, {0, 0, NULL}},
    {MEDIA_TYPE_WEBP, {0, sizeof RIFF_MAGIC, RIFF_MAGIC}, {WEBP_AT, sizeof WEBP_MAGIC, WEBP_MAGIC}},
    {MEDIA_TYPE_WEBM, {0, sizeof WEBM_MAGIC, WEBM_MAGIC}, {0, 0, NULL}}};

typedef struct media_brand {
    const char *name;
    media_type type;
} media_brand;

static const media_brand BRANDS[] = {
    {"isom", MEDIA_TYPE_MP4}, {"iso2", MEDIA_TYPE_MP4}, {"iso3", MEDIA_TYPE_MP4}, {"iso4", MEDIA_TYPE_MP4},
    {"iso5", MEDIA_TYPE_MP4}, {"iso6", MEDIA_TYPE_MP4}, {"mp41", MEDIA_TYPE_MP4}, {"mp42", MEDIA_TYPE_MP4},
    {"avc1", MEDIA_TYPE_MP4}, {"M4V ", MEDIA_TYPE_MP4}, {"MSNV", MEDIA_TYPE_MP4}, {"3gp4", MEDIA_TYPE_MP4},
    {"3gp5", MEDIA_TYPE_MP4}, {"qt  ", MEDIA_TYPE_QUICKTIME}};

static bool holds(const unsigned char *bytes, size_t len, const media_magic *magic) {
    if (magic->len == 0) return true;
    if (len < magic->offset || len - magic->offset < magic->len) return false;
    return memcmp(bytes + magic->offset, magic->bytes, magic->len) == 0;
}

static media_type branded(const unsigned char *bytes, size_t len) {
    if (!holds(bytes, len, &FILE_BOX) || len < BRAND_AT + BRAND_BYTES) return MEDIA_TYPE_UNKNOWN;
    for (size_t index = 0; index < sizeof BRANDS / sizeof BRANDS[0]; index++) {
        if (memcmp(bytes + BRAND_AT, BRANDS[index].name, BRAND_BYTES) == 0) return BRANDS[index].type;
    }
    return MEDIA_TYPE_UNKNOWN;
}

media_type media_sniff(const unsigned char *bytes, size_t len) {
    if (bytes == NULL) return MEDIA_TYPE_UNKNOWN;
    for (size_t index = 0; index < sizeof SIGNATURES / sizeof SIGNATURES[0]; index++) {
        const media_signature *signature = &SIGNATURES[index];
        if (holds(bytes, len, &signature->first) && holds(bytes, len, &signature->second)) return signature->type;
    }
    return branded(bytes, len);
}

bool media_type_is_image(media_type type) {
    return type == MEDIA_TYPE_JPEG || type == MEDIA_TYPE_PNG || type == MEDIA_TYPE_WEBP;
}

bool media_type_is_video(media_type type) {
    return type == MEDIA_TYPE_MP4 || type == MEDIA_TYPE_WEBM || type == MEDIA_TYPE_QUICKTIME;
}
