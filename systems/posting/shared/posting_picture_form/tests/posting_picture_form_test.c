#include <stdio.h>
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

static uint8_t form_unit_of(uint8_t service, const char *ending) {
    char address[64];
    (void)snprintf(address, sizeof address, "https://media.example.test/%s?a=.webp", ending);
    return form_unit_check(service, 1u, address);
}

static void t_picture_form_takes_only_what_is_listed(ctest_t *test) {
    static const char *const endings[12] = {"a.jpg", "a.JPEG", "a.PNG", "a.WebP", "a.gif", "a.bmp",
                                              "a.tif", "a.TIFF", "a.avif", "a.heic", "a.HEIF", "a.svg"};
    static const uint8_t formats[12] = {0, 0, 2, 3, 4, 5, 6, 6, 7, 8, 8, 9};
    static const char *const taken[6] = {"", "02", "", "02", "02456", "0"};
    for (uint8_t service = 1; service < 6; service++) {
        if (service == 2u) continue;
        for (size_t index = 0; index < 12; index++) {
            bool takes = strchr(taken[service], '0' + formats[index]) != NULL;
            CHECK_EQ_U64(test, form_unit_of(service, endings[index]), takes ? 0 : service * 16u + formats[index]);
        }
    }
}

static void t_picture_form_says_when_it_cannot_judge(ctest_t *test) {
    static const char *const endings[6] = {"a", "a.webp/", "a.webp.", "a.xyz", "webp", ""};
    for (size_t index = 0; index < 6; index++) {
        CHECK_EQ_U64(test, form_unit_of(1u, endings[index]), POSTING_PICTURE_FORM_UNKNOWN);
        CHECK_EQ_U64(test, form_unit_of(5u, endings[index]), POSTING_PICTURE_FORM_UNKNOWN);
        CHECK_EQ_U64(test, form_unit_of(2u, endings[index]), POSTING_PICTURE_FORM_ENDING);
    }
    for (uint8_t service = 6; service != 1u; service++) {
        CHECK_EQ_U64(test, form_unit_of(service, "a.webp"), POSTING_PICTURE_FORM_OK);
        CHECK_EQ_U64(test, form_unit_of(service, "a"), POSTING_PICTURE_FORM_OK);
    }
}

static void t_picture_form_trusts_a_prefix_but_not_for_viber(ctest_t *test) {
    core_str_t address = core_str_from_cstr("https://media.example.test/as=jpeg/a.webp");
    for (uint8_t service = 0; service < 7; service++) {
        posting_picture_form_rule rule = {.formats = 1u, .service = service, .converted = 1u};
        CHECK_EQ_U64(test, posting_picture_form_check(&rule, address), service == 2u ? POSTING_PICTURE_FORM_ENDING : POSTING_PICTURE_FORM_OK);
    }
}

static void t_picture_form_reads_the_setting_like_the_channel(ctest_t *test) {
    static const uint8_t refused[16] = {0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    for (uint16_t formats = 0; formats < 16; formats++) {
        uint8_t expected = refused[formats] != 0 ? POSTING_PICTURE_FORM_SETTING : POSTING_PICTURE_FORM_OK;
        CHECK_EQ_U64(test, form_unit_check(2u, formats, "https://media.example.test/a.jpg"), expected);
    }
}

static bool form_unit_words(uint8_t why, const char *expected) {
    posting_picture_form_text words = posting_picture_form_words(why);
    char whole[160];
    if (words.start == NULL || words.rest == NULL) return false;
    (void)snprintf(whole, sizeof whole, "%s%s", words.start, words.rest);
    return strcmp(whole, expected) == 0;
}

static void t_picture_form_words_name_the_cause(ctest_t *test) {
    static const uint8_t silent[7] = {POSTING_PICTURE_FORM_OK, POSTING_PICTURE_FORM_UNKNOWN, 16u, 17u, 26u, 32u + 3u, 255u};
    for (size_t index = 0; index < 7; index++) CHECK(test, posting_picture_form_words(silent[index]).start == NULL);
    CHECK(test, form_unit_words(POSTING_PICTURE_FORM_ENDING,
                                "this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of this post ends otherwise"));
    CHECK(test, form_unit_words(POSTING_PICTURE_FORM_SETTING,
                                "this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out"));
    CHECK(test, form_unit_words(form_unit_of(1u, "a.webp"), "Telegram does not take WebP pictures, and a picture of this post is one"));
    CHECK(test, form_unit_words(form_unit_of(3u, "a.gif"), "Google does not take GIF pictures, and a picture of this post is one"));
    CHECK(test, form_unit_words(form_unit_of(4u, "a.avif"), "Facebook does not take AVIF pictures, and a picture of this post is one"));
    CHECK(test, form_unit_words(form_unit_of(5u, "a.png"), "Instagram does not take PNG pictures, and a picture of this post is one"));
}

static void t_picture_form_words_name_every_format(ctest_t *test) {
    static const char *const names[10] = {"", "", "PNG ", "WebP ", "GIF ", "BMP ", "TIFF ", "AVIF ", "HEIC ", "SVG "};
    for (uint8_t format = POSTING_PICTURE_FORM_PNG; format <= POSTING_PICTURE_FORM_LAST; format++) {
        posting_picture_form_text words = posting_picture_form_words((uint8_t)(80u + format));
        CHECK(test, words.rest != NULL && strncmp(words.rest, names[format], strlen(names[format])) == 0);
    }
}

CTEST_SUITE("posting_picture_form",
            {"wants_the_ending_of_the_path", t_picture_form_wants_the_ending_of_the_path},
            {"takes_only_what_is_listed", t_picture_form_takes_only_what_is_listed},
            {"says_when_it_cannot_judge", t_picture_form_says_when_it_cannot_judge},
            {"trusts_a_prefix_but_not_for_viber", t_picture_form_trusts_a_prefix_but_not_for_viber},
            {"words_name_every_format", t_picture_form_words_name_every_format},
            {"reads_the_setting_like_the_channel", t_picture_form_reads_the_setting_like_the_channel},
            {"words_name_the_cause", t_picture_form_words_name_the_cause})
