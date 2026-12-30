#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"

static _Alignas(16) unsigned char fields_memory[65536];
static char fields_images[EDITORIAL_IMAGES_BYTES];

static uint8_t fields_read_images(ctest_t *test, const char *text, uint8_t *count) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    uint8_t reason = 0;
    CHECK(test, core_arena_init(&arena, fields_memory, sizeof fields_memory));
    CHECK_EQ_U64(test, json_parse(&arena, core_str_from_cstr(text), NULL, (json_output_t){&root, &offset}), JSON_OK);
    CHECK_EQ_U64(test, posting_fields_parse_images(root, fields_images, count, &reason), reason == 0);
    return reason;
}

static void t_fields_hex_is_exact_and_lowercase(ctest_t *test) {
    static const char *const BAD[] = {"", "00ab7", "00ab7ff", "00AB7f", "00ab7g", "000000", "00ab7f00"};
    uint8_t value[3] = {0};
    char written[6];
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        CHECK(test, !posting_fields_parse_hex(core_str_from_cstr(BAD[index]), value, sizeof value));
    }
    CHECK(test, posting_fields_parse_hex(core_str_from_cstr("00ab7f"), value, sizeof value));
    CHECK_EQ_U64(test, value[1], 0xabu);
    posting_fields_format_hex(value, sizeof value, written);
    CHECK_EQ_I64(test, memcmp(written, "00ab7f", sizeof written), 0);
}

static void t_fields_picture_names_are_checked(ctest_t *test) {
    uint8_t count = 9u;
    CHECK_EQ_U64(test, fields_read_images(test, "[]", &count), 0);
    CHECK_EQ_U64(test, count, 0);
    CHECK_EQ_U64(test, fields_read_images(test, "[\"wide-1\",\"square\"]", &count), 0);
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_STR(test, fields_images, "wide-1");
    CHECK_EQ_STR(test, fields_images + EDITORIAL_IMAGE_NAME_BYTES, "square");
    CHECK_EQ_U64(test, fields_read_images(test, "{}", &count), POSTING_REASON_BAD_ARGS);
    CHECK_EQ_U64(test, fields_read_images(test, "[\"\"]", &count), POSTING_REASON_BAD_RULE);
    CHECK_EQ_U64(test, fields_read_images(test, "[7]", &count), POSTING_REASON_BAD_RULE);
    CHECK_EQ_U64(test, fields_read_images(test, "[\"Wide\"]", &count), POSTING_REASON_BAD_RULE);
    CHECK_EQ_U64(test, fields_read_images(test, "[\"a\",\"b\",\"c\",\"d\"]", &count), 0);
    CHECK_EQ_U64(test, count, EDITORIAL_IMAGES_MAX);
    CHECK_EQ_U64(test, fields_read_images(test, "[\"a\",\"b\",\"c\",\"d\",\"e\"]", &count),
                 POSTING_REASON_TOO_MANY_IMAGES);
}

CTEST_SUITE("posting_fields",
            {"hex_is_exact_and_lowercase", t_fields_hex_is_exact_and_lowercase},
            {"picture_names_are_checked", t_fields_picture_names_are_checked})
