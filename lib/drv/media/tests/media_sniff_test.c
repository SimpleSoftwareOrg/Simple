#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static const unsigned char JPEG[] = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10};
static const unsigned char PNG[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00};
static const unsigned char WEBP[] = {0x52, 0x49, 0x46, 0x46, 0x24, 0x00, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50, 0x56};
static const unsigned char MP4[] = {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70, 0x69, 0x73, 0x6F, 0x6D};
static const unsigned char WEBM[] = {0x1A, 0x45, 0xDF, 0xA3, 0x9F};

static media_type branded(const char *brand) {
    unsigned char bytes[sizeof MP4];
    memcpy(bytes, MP4, sizeof MP4);
    memcpy(bytes + 8, brand, 4);
    return media_sniff(bytes, sizeof bytes);
}

static void t_each_signature_is_known(ctest_t *test) {
    CHECK_EQ_U64(test, media_sniff(JPEG, sizeof JPEG), MEDIA_TYPE_JPEG);
    CHECK_EQ_U64(test, media_sniff(PNG, sizeof PNG), MEDIA_TYPE_PNG);
    CHECK_EQ_U64(test, media_sniff(WEBP, sizeof WEBP), MEDIA_TYPE_WEBP);
    CHECK_EQ_U64(test, media_sniff(MP4, sizeof MP4), MEDIA_TYPE_MP4);
    CHECK_EQ_U64(test, media_sniff(WEBM, sizeof WEBM), MEDIA_TYPE_WEBM);
}

static void t_type_numbers_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MEDIA_TYPE_UNKNOWN, 0);
    CHECK_EQ_U64(test, MEDIA_TYPE_JPEG, 1);
    CHECK_EQ_U64(test, MEDIA_TYPE_PNG, 2);
    CHECK_EQ_U64(test, MEDIA_TYPE_WEBP, 3);
    CHECK_EQ_U64(test, MEDIA_TYPE_MP4, 4);
    CHECK_EQ_U64(test, MEDIA_TYPE_WEBM, 5);
    CHECK_EQ_U64(test, MEDIA_TYPE_MARKDOWN, 6);
    CHECK_EQ_U64(test, MEDIA_TYPE_QUICKTIME, 7);
}

static void t_a_signature_is_known_at_its_exact_length_and_not_one_byte_short(ctest_t *test) {
    CHECK_EQ_U64(test, media_sniff(JPEG, 3), MEDIA_TYPE_JPEG);
    CHECK_EQ_U64(test, media_sniff(JPEG, 2), MEDIA_TYPE_UNKNOWN);
    CHECK_EQ_U64(test, media_sniff(PNG, 8), MEDIA_TYPE_PNG);
    CHECK_EQ_U64(test, media_sniff(PNG, 7), MEDIA_TYPE_UNKNOWN);
    CHECK_EQ_U64(test, media_sniff(WEBP, 12), MEDIA_TYPE_WEBP);
    CHECK_EQ_U64(test, media_sniff(WEBP, 11), MEDIA_TYPE_UNKNOWN);
    CHECK_EQ_U64(test, media_sniff(MP4, 12), MEDIA_TYPE_MP4);
    CHECK_EQ_U64(test, media_sniff(MP4, 11), MEDIA_TYPE_UNKNOWN);
    CHECK_EQ_U64(test, media_sniff(WEBM, 4), MEDIA_TYPE_WEBM);
    CHECK_EQ_U64(test, media_sniff(WEBM, 3), MEDIA_TYPE_UNKNOWN);
}

static void t_one_changed_signature_byte_is_unknown(ctest_t *test) {
    unsigned char bytes[sizeof WEBP];
    const size_t webp_places[] = {0, 1, 2, 3, 8, 9, 10, 11};
    for (size_t index = 0; index < sizeof webp_places / sizeof webp_places[0]; index++) {
        memcpy(bytes, WEBP, sizeof WEBP);
        bytes[webp_places[index]] = bytes[webp_places[index]] == 0x00 ? 0x01 : 0x00;
        CHECK_EQ_U64(test, media_sniff(bytes, sizeof bytes), MEDIA_TYPE_UNKNOWN);
    }
    for (size_t index = 0; index < 8; index++) {
        memcpy(bytes, PNG, sizeof PNG);
        bytes[index] = bytes[index] == 0x00 ? 0x01 : 0x00;
        CHECK_EQ_U64(test, media_sniff(bytes, sizeof PNG), MEDIA_TYPE_UNKNOWN);
    }
    memcpy(bytes, MP4, sizeof MP4);
    bytes[7] = 0x71;
    CHECK_EQ_U64(test, media_sniff(bytes, sizeof MP4), MEDIA_TYPE_UNKNOWN);
}

static void t_the_free_bytes_of_webp_and_mp4_take_any_value(ctest_t *test) {
    unsigned char bytes[sizeof WEBP];
    memcpy(bytes, WEBP, sizeof WEBP);
    memset(bytes + 4, 0xFF, 4);
    CHECK_EQ_U64(test, media_sniff(bytes, sizeof bytes), MEDIA_TYPE_WEBP);
    memcpy(bytes, MP4, sizeof MP4);
    memset(bytes, 0x7F, 4);
    CHECK_EQ_U64(test, media_sniff(bytes, sizeof MP4), MEDIA_TYPE_MP4);
}

static void t_the_brand_decides_within_the_mp4_family(ctest_t *test) {
    const char *videos[] = {"isom", "iso2", "iso3", "iso4", "iso5", "iso6", "mp41", "mp42", "avc1", "M4V ", "MSNV", "3gp4", "3gp5"};
    const char *others[] = {"heic", "heix", "heim", "heis", "hevc", "hevx", "mif1", "msf1", "avif", "avis",
                            "M4A ", "crx ", "jp2 ", "ISOM", "qt 1", "    "};
    for (size_t index = 0; index < sizeof videos / sizeof videos[0]; index++) {
        CHECK_EQ_U64(test, branded(videos[index]), MEDIA_TYPE_MP4);
    }
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_U64(test, branded(others[index]), MEDIA_TYPE_UNKNOWN);
    }
    CHECK_EQ_U64(test, branded("qt  "), MEDIA_TYPE_QUICKTIME);
}

static void t_html_svg_and_nothing_are_unknown(ctest_t *test) {
    const char *texts[] = {"<!DOCTYPE html><html>", "<svg xmlns=\"x\">", "GIF89a......", "%PDF-1.7", ""};
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        CHECK_EQ_U64(test, media_sniff(mediakit_bytes(texts[index]), strlen(texts[index])), MEDIA_TYPE_UNKNOWN);
    }
    CHECK_EQ_U64(test, media_sniff(NULL, 10), MEDIA_TYPE_UNKNOWN);
}

static void t_images_and_videos_are_told_apart(ctest_t *test) {
    static const bool images[] = {false, true, true, true, false, false, false, false, false};
    static const bool videos[] = {false, false, false, false, true, true, false, true, false};
    for (uint32_t type = MEDIA_TYPE_UNKNOWN; type <= MEDIA_TYPE_QUICKTIME + 1u; type++) {
        CHECK_EQ_U64(test, media_type_is_image(type), images[type]);
        CHECK_EQ_U64(test, media_type_is_video(type), videos[type]);
    }
}

CTEST_SUITE("media_sniff",
            {"each_signature_is_known", t_each_signature_is_known},
            {"type_numbers_are_pinned", t_type_numbers_are_pinned},
            {"a_signature_is_known_at_its_exact_length_and_not_one_byte_short",
             t_a_signature_is_known_at_its_exact_length_and_not_one_byte_short},
            {"one_changed_signature_byte_is_unknown", t_one_changed_signature_byte_is_unknown},
            {"the_free_bytes_of_webp_and_mp4_take_any_value", t_the_free_bytes_of_webp_and_mp4_take_any_value},
            {"the_brand_decides_within_the_mp4_family", t_the_brand_decides_within_the_mp4_family},
            {"html_svg_and_nothing_are_unknown", t_html_svg_and_nothing_are_unknown},
            {"images_and_videos_are_told_apart", t_images_and_videos_are_told_apart})
