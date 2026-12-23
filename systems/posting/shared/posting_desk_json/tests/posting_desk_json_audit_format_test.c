#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_format_out[128];

static void posting_desk_json_audit_format_reset(void) {
    memset(posting_desk_json_audit_format_out, 'Z', sizeof posting_desk_json_audit_format_out);
}

static void posting_desk_json_audit_format_guard(ctest_t *test, size_t start) {
    for (size_t idx = start; idx < sizeof posting_desk_json_audit_format_out; idx++) {
        CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[idx], 0x5Au);
    }
}

static void posting_desk_json_audit_format_untypeable_singular_plural_and_max(ctest_t *test) {
    size_t note_len;
    note_len = posting_desk_json_format_untypeable(1u, posting_desk_json_audit_format_out,
                                                   sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 44u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "bad_content: text not typeable (1 character)");
    note_len = posting_desk_json_format_untypeable(2u, posting_desk_json_audit_format_out,
                                                   sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 45u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "bad_content: text not typeable (2 characters)");
    note_len = posting_desk_json_format_untypeable(4294967295u, posting_desk_json_audit_format_out,
                                                   sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 54u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out,
                 "bad_content: text not typeable (4294967295 characters)");
}

static void posting_desk_json_audit_format_untypeable_zero_count(ctest_t *test) {
    size_t note_len = posting_desk_json_format_untypeable(0u, posting_desk_json_audit_format_out,
                                                         sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 45u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "bad_content: text not typeable (0 characters)");
}

static void posting_desk_json_audit_format_untypeable_buffer_limit(ctest_t *test) {
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_untypeable(1u, posting_desk_json_audit_format_out, 45u);
    CHECK_EQ_U64(test, note_len, 44u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "bad_content: text not typeable (1 character)");
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[44], 0u);
    posting_desk_json_audit_format_guard(test, 45u);
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_untypeable(1u, posting_desk_json_audit_format_out, 44u);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    posting_desk_json_audit_format_guard(test, 44u);
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_untypeable(2u, posting_desk_json_audit_format_out, 46u);
    CHECK_EQ_U64(test, note_len, 45u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "bad_content: text not typeable (2 characters)");
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[45], 0u);
    posting_desk_json_audit_format_guard(test, 46u);
}

static void posting_desk_json_audit_format_untypeable_null_and_zero_capacity(ctest_t *test) {
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_untypeable(1u, NULL, 128u);
    CHECK_EQ_U64(test, note_len, 0u);
    posting_desk_json_audit_format_guard(test, 0u);
    note_len = posting_desk_json_format_untypeable(1u, posting_desk_json_audit_format_out, 0u);
    CHECK_EQ_U64(test, note_len, 0u);
    posting_desk_json_audit_format_guard(test, 0u);
    note_len = posting_desk_json_format_untypeable(1u, posting_desk_json_audit_format_out, 1u);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    posting_desk_json_audit_format_guard(test, 1u);
}

static void posting_desk_json_audit_format_wait_note_images_and_priority(ctest_t *test) {
    posting_desk_json_result res = {.status = 3u};
    size_t note_len;
    note_len = posting_desk_json_format_wait_note(&res, 1u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 33u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "desk cannot take images (1 image)");
    note_len = posting_desk_json_format_wait_note(&res, 2u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 34u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "desk cannot take images (2 images)");
    note_len = posting_desk_json_format_wait_note(&res, 255u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 36u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "desk cannot take images (255 images)");
}

static void posting_desk_json_audit_format_wait_note_images_buffer_limit(ctest_t *test) {
    posting_desk_json_result res = {.status = 0u};
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 1u, posting_desk_json_audit_format_out, 34u);
    CHECK_EQ_U64(test, note_len, 33u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "desk cannot take images (1 image)");
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[33], 0u);
    posting_desk_json_audit_format_guard(test, 34u);
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 1u, posting_desk_json_audit_format_out, 33u);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    posting_desk_json_audit_format_guard(test, 33u);
}

static void posting_desk_json_audit_format_wait_note_too_long_and_ok(ctest_t *test) {
    posting_desk_json_result res = {.status = 3u};
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out, 37u);
    CHECK_EQ_U64(test, note_len, 36u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "desk field object exceeds 8192 bytes");
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[36], 0u);
    posting_desk_json_audit_format_guard(test, 37u);
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out, 36u);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    posting_desk_json_audit_format_guard(test, 36u);
    res.status = 0u;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
}

static void posting_desk_json_audit_format_wait_note_bad_arg_status_empty(ctest_t *test) {
    posting_desk_json_result res = {.status = 1u};
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    posting_desk_json_audit_format_guard(test, 1u);
}

static void posting_desk_json_audit_format_wait_note_untypeable_messages(ctest_t *test) {
    posting_desk_json_result res = {
        .first_field = "body_text",
        .untypeable_count = 2u,
        .status = 2u,
    };
    size_t note_len;
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 59u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out,
                 "desk cannot type post (2 characters, first field body_text)");
    res.first_field = "title";
    res.untypeable_count = 1u;
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 54u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out,
                 "desk cannot type post (1 character, first field title)");
    res.first_field = NULL;
    res.untypeable_count = 3u;
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 57u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out,
                 "desk cannot type post (3 characters, first field unknown)");
}

static void posting_desk_json_audit_format_wait_note_untypeable_buffer_limit(ctest_t *test) {
    posting_desk_json_result res = {
        .first_field = "body_text",
        .untypeable_count = 2u,
        .status = 2u,
    };
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out, 60u);
    CHECK_EQ_U64(test, note_len, 59u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out,
                 "desk cannot type post (2 characters, first field body_text)");
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[59], 0u);
    posting_desk_json_audit_format_guard(test, 60u);
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out, 59u);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    posting_desk_json_audit_format_guard(test, 59u);
}

static void posting_desk_json_audit_format_wait_note_null_and_zero_capacity(ctest_t *test) {
    posting_desk_json_result res = {.status = 3u};
    size_t note_len;
    posting_desk_json_audit_format_reset();
    note_len = posting_desk_json_format_wait_note(&res, 0u, NULL, 128u);
    CHECK_EQ_U64(test, note_len, 0u);
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out, 0u);
    CHECK_EQ_U64(test, note_len, 0u);
    posting_desk_json_audit_format_guard(test, 0u);
    note_len = posting_desk_json_format_wait_note(NULL, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 0u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_format_out[0], 0u);
    note_len = posting_desk_json_format_wait_note(NULL, 2u, NULL, 128u);
    CHECK_EQ_U64(test, note_len, 0u);
}

static void posting_desk_json_audit_format_never_contains_post_text(ctest_t *test) {
    posting_desk_json_fields fields = {.body_text = core_str_from_cstr("SecretPostText\xE2\x80\xAE")};
    posting_desk_json_result res =
        posting_desk_json_build(&fields, posting_desk_json_audit_format_out, sizeof posting_desk_json_audit_format_out);
    size_t note_len;
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 1u);
    CHECK_EQ_STR(test, res.first_field, "body_text");
    note_len = posting_desk_json_format_wait_note(&res, 0u, posting_desk_json_audit_format_out,
                                                  sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 58u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out,
                 "desk cannot type post (1 character, first field body_text)");
    CHECK(test, strstr(posting_desk_json_audit_format_out, "SecretPostText") == NULL);
    note_len = posting_desk_json_format_untypeable(res.untypeable_count, posting_desk_json_audit_format_out,
                                                   sizeof posting_desk_json_audit_format_out);
    CHECK_EQ_U64(test, note_len, 44u);
    CHECK_EQ_STR(test, posting_desk_json_audit_format_out, "bad_content: text not typeable (1 character)");
    CHECK(test, strstr(posting_desk_json_audit_format_out, "SecretPostText") == NULL);
}

CTEST_SUITE("posting_desk_json_audit_format",
            {"format_untypeable_singular_plural_and_max",
             posting_desk_json_audit_format_untypeable_singular_plural_and_max},
            {"format_untypeable_zero_count", posting_desk_json_audit_format_untypeable_zero_count},
            {"format_untypeable_buffer_limit", posting_desk_json_audit_format_untypeable_buffer_limit},
            {"format_untypeable_null_and_zero_capacity",
             posting_desk_json_audit_format_untypeable_null_and_zero_capacity},
            {"format_wait_note_images_and_priority", posting_desk_json_audit_format_wait_note_images_and_priority},
            {"format_wait_note_images_buffer_limit", posting_desk_json_audit_format_wait_note_images_buffer_limit},
            {"format_wait_note_too_long_and_ok", posting_desk_json_audit_format_wait_note_too_long_and_ok},
            {"format_wait_note_bad_arg_status_empty",
             posting_desk_json_audit_format_wait_note_bad_arg_status_empty},
            {"format_wait_note_untypeable_messages", posting_desk_json_audit_format_wait_note_untypeable_messages},
            {"format_wait_note_untypeable_buffer_limit",
             posting_desk_json_audit_format_wait_note_untypeable_buffer_limit},
            {"format_wait_note_null_and_zero_capacity",
             posting_desk_json_audit_format_wait_note_null_and_zero_capacity},
            {"format_never_contains_post_text", posting_desk_json_audit_format_never_contains_post_text})
