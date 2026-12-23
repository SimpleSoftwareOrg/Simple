#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

static uint8_t form_unit_check(uint8_t service, uint16_t formats, const char *address) {
    posting_picture_form_rule rule = {.formats = formats, .service = service};
    return posting_picture_form_check(&rule, core_str_from_cstr(address));
}

static void t_picture_form_wants_the_ending_of_the_path(ctest_t *test) {
    static const char *const taken[] = {"https://media.example.test/a.jpg", "https://media.example.test/a.JPEG",
                                        "https://media.example.test/a.JpG?size=1", "https://media.example.test/a.jpeg#top",
                                        "https://media.example.test/as=jpeg/a.jpg", "https://media.example.test/.jpg"};
    static const char *const refused[] = {"https://media.example.test/a.webp", "https://media.example.test/as=jpeg/a.webp",
                                          "https://media.example.test/a.webp?x=.jpg", "https://media.example.test/a.webp#.jpg",
                                          "https://media.example.test/a.jpg/", "https://media.example.test/a.jpgx",
                                          "https://media.example.test/ajpg", "https://media.example.test/a.jp",
                                          "https://media.example.test/a.\nJPG", "https://a.jpg", "http://media.example.test/a.jpg",
                                          "https://media.example.test/a.Npg", ""};
    for (size_t index = 0; index < sizeof taken / sizeof taken[0]; index++) {
        CHECK_EQ_U64(test, form_unit_check(2u, 1u, taken[index]), POSTING_PICTURE_FORM_OK);
    }
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_U64(test, form_unit_check(2u, 1u, refused[index]), POSTING_PICTURE_FORM_ENDING);
    }
    CHECK(test, !posting_picture_form_is_jpeg((core_str_t){NULL, 0}));
}

static void t_picture_form_asks_one_service_only(ctest_t *test) {
    for (uint8_t service = 0; service < 9; service++) {
        uint8_t expected = service == 2u ? POSTING_PICTURE_FORM_ENDING : POSTING_PICTURE_FORM_OK;
        CHECK_EQ_U64(test, form_unit_check(service, 1u, "https://media.example.test/a.webp"), expected);
        if (service != 2u) CHECK_EQ_U64(test, form_unit_check(service, 2u, ""), POSTING_PICTURE_FORM_OK);
    }
}

static void t_picture_form_reads_the_setting_like_the_channel(ctest_t *test) {
    static const uint8_t refused[16] = {0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    for (uint16_t formats = 0; formats < 16; formats++) {
        uint8_t expected = refused[formats] != 0 ? POSTING_PICTURE_FORM_SETTING : POSTING_PICTURE_FORM_OK;
        CHECK_EQ_U64(test, form_unit_check(2u, formats, "https://media.example.test/a.jpg"), expected);
    }
}

static void t_picture_form_words_name_the_cause(ctest_t *test) {
    CHECK(test, posting_picture_form_words(POSTING_PICTURE_FORM_OK) == NULL);
    CHECK(test, posting_picture_form_words(3u) == NULL);
    CHECK(test, strcmp(posting_picture_form_words(POSTING_PICTURE_FORM_ENDING),
                       "this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of this post ends"
                       " otherwise") == 0);
    CHECK(test, strcmp(posting_picture_form_words(POSTING_PICTURE_FORM_SETTING),
                       "this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out") == 0);
}

CTEST_SUITE("posting_picture_form",
            {"wants_the_ending_of_the_path", t_picture_form_wants_the_ending_of_the_path},
            {"asks_one_service_only", t_picture_form_asks_one_service_only},
            {"reads_the_setting_like_the_channel", t_picture_form_reads_the_setting_like_the_channel},
            {"words_name_the_cause", t_picture_form_words_name_the_cause})
