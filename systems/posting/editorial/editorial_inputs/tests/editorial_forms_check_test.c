#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"

static editorial_route_form_set forms_check_full(void) {
    editorial_route_form_set form = {.route_id = 64, .channel = 16, .parts = 127, .date_style = 1, .image_max = 4,
                                     .variant_count = 2, .enabled = 1, .lang_two = {'e', 'n'},
                                     .text_max_chars = 8192};
    memcpy(form.variants, "square", 6);
    memcpy(form.variants + 32, "landscape-text", 14);
    return form;
}

static editorial_route_form_set forms_check_removal(void) {
    return (editorial_route_form_set){.route_id = 1, .channel = 1};
}

static void t_forms_check_accepts_full_and_empty_forms(ctest_t *test) {
    editorial_route_form_set form = forms_check_full();
    CHECK(test, editorial_route_form_valid(&form));
    form = (editorial_route_form_set){.route_id = 1, .channel = 1, .enabled = 1};
    CHECK(test, editorial_route_form_valid(&form));
    CHECK(test, !editorial_route_form_valid(NULL));
}

static void t_forms_check_refuses_route_channel_and_enabled_past_the_edge(ctest_t *test) {
    editorial_route_form_set form = forms_check_full();
    form.route_id = 0;
    CHECK(test, !editorial_route_form_valid(&form));
    form.route_id = 65;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_full();
    form.channel = 0;
    CHECK(test, !editorial_route_form_valid(&form));
    form.channel = 17;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_full();
    form.enabled = 2;
    CHECK(test, !editorial_route_form_valid(&form));
}

static void t_forms_check_refuses_settings_past_the_edge(ctest_t *test) {
    editorial_route_form_set form = forms_check_full();
    form.parts = 128;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_full();
    form.date_style = 2;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_full();
    form.image_max = 5;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_full();
    form.text_max_chars = 8193;
    CHECK(test, !editorial_route_form_valid(&form));
}

static void t_forms_check_second_language_is_absent_or_two_letters(ctest_t *test) {
    editorial_route_form_set form = forms_check_full();
    memset(form.lang_two, 0, 2);
    CHECK(test, editorial_route_form_valid(&form));
    form.lang_two[0] = 'e';
    CHECK(test, !editorial_route_form_valid(&form));
    form.lang_two[1] = 'N';
    CHECK(test, !editorial_route_form_valid(&form));
    form.lang_two[0] = 0;
    form.lang_two[1] = 'n';
    CHECK(test, !editorial_route_form_valid(&form));
}

static void t_forms_check_variant_names_and_count_agree(ctest_t *test) {
    editorial_route_form_set form = forms_check_full();
    form.variant_count = 1;
    CHECK(test, !editorial_route_form_valid(&form));
    form.variant_count = 3;
    CHECK(test, !editorial_route_form_valid(&form));
    form.variant_count = 5;
    CHECK(test, !editorial_route_form_valid(&form));
    memset(form.variants, 'z', 128);
    form.variant_count = 4;
    CHECK(test, editorial_route_form_valid(&form));
}

static void t_forms_check_variant_names_hold_only_their_letters(ctest_t *test) {
    editorial_route_form_set form = forms_check_full();
    form.variants[2] = '_';
    CHECK(test, !editorial_route_form_valid(&form));
    form.variants[2] = 'Q';
    CHECK(test, !editorial_route_form_valid(&form));
    form.variants[2] = 0;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_full();
    form.variants[31] = 'x';
    CHECK(test, !editorial_route_form_valid(&form));
}

static void t_forms_check_removal_holds_nothing_else(ctest_t *test) {
    editorial_route_form_set form = forms_check_removal();
    CHECK(test, editorial_route_form_valid(&form));
    form.parts = 1;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_removal();
    form.date_style = 1;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_removal();
    form.image_max = 1;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_removal();
    form.text_max_chars = 1;
    CHECK(test, !editorial_route_form_valid(&form));
}

static void t_forms_check_removal_holds_no_language_or_variant(ctest_t *test) {
    editorial_route_form_set form = forms_check_removal();
    form.lang_two[0] = 'e';
    form.lang_two[1] = 'n';
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_removal();
    form.variant_count = 1;
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_removal();
    form.variants[127] = 'x';
    CHECK(test, !editorial_route_form_valid(&form));
    form = forms_check_removal();
    form.route_id = 0;
    CHECK(test, !editorial_route_form_valid(&form));
}

static bool forms_check_prefix(const char *prefix) {
    return editorial_image_prefix_valid(prefix, strlen(prefix));
}

static void t_forms_check_prefix_is_a_path_piece(ctest_t *test) {
    CHECK(test, forms_check_prefix("convert/width=1080,format=jpeg/"));
    CHECK(test, forms_check_prefix("a.b/"));
    CHECK(test, forms_check_prefix(""));
    CHECK(test, editorial_image_prefix_valid(NULL, 0));
    CHECK(test, !editorial_image_prefix_valid(NULL, 1));
}

static void t_forms_check_prefix_refuses_other_paths(ctest_t *test) {
    CHECK(test, !forms_check_prefix("/"));
    CHECK(test, !forms_check_prefix("/convert/"));
    CHECK(test, !forms_check_prefix("convert"));
    CHECK(test, !forms_check_prefix("a/../b/"));
    CHECK(test, !forms_check_prefix("a?b/"));
    CHECK(test, !forms_check_prefix("a#b/"));
}

static bool forms_check_settable(const char *prefix) {
    return editorial_image_prefix_settable(prefix, strlen(prefix));
}

static void t_forms_check_star_stands_for_the_path(ctest_t *test) {
    static const char *const good[] = {"jpeg/*.jpeg", "jpeg/*.jpg", "a/b=1,c/*.jpeg"};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK(test, forms_check_prefix(good[index]));
        CHECK(test, forms_check_settable(good[index]));
    }
    CHECK(test, forms_check_settable("as=jpeg/"));
    CHECK(test, forms_check_settable(""));
    CHECK(test, !editorial_image_prefix_settable(NULL, 1));
}

static void t_forms_check_every_other_star_is_refused(ctest_t *test) {
    static const char after_a_slash[] = "/*.jpeg";
    static const char *const bad[] = {"*", "*.jpeg", "/*.jpeg", "jpeg*.jpeg", "jpeg/*", "jpeg/*.", "jpeg/*.webp", "jpeg/*.JPEG",
                                      "jpeg/*jpeg", "jpeg/**.jpeg", "*/*.jpeg", "jpeg/*.jpeg*", "jpeg/*.jpegs", "jpeg/*/one.jpeg",
                                      "/jpeg/*.jpeg", "a/../*.jpeg", "a?b/*.jpeg", "a#b/*.jpeg", "a b/*.jpeg", "jpeg/.jpeg"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !forms_check_prefix(bad[index]));
        CHECK(test, !forms_check_settable(bad[index]));
    }
    CHECK(test, !editorial_image_prefix_valid(after_a_slash + 1, 6));
}

static void t_forms_check_an_older_star_is_kept_and_not_set_again(ctest_t *test) {
    static const char *const older[] = {"a*b/", "*/", "jpeg/*/", "jpeg/*.jpeg/", "**/"};
    for (size_t index = 0; index < sizeof older / sizeof older[0]; index++) {
        CHECK(test, forms_check_prefix(older[index]));
        CHECK(test, !forms_check_settable(older[index]));
    }
}

static void t_forms_check_a_star_form_has_160_bytes(ctest_t *test) {
    char prefix[161];
    memset(prefix, 'a', sizeof prefix);
    memcpy(prefix + 153, "/*.jpeg", 7);
    CHECK(test, editorial_image_prefix_settable(prefix, 160));
    memset(prefix, 'a', sizeof prefix);
    memcpy(prefix + 154, "/*.jpeg", 7);
    CHECK(test, !editorial_image_prefix_settable(prefix, 161));
    CHECK(test, !editorial_image_prefix_valid(prefix, 161));
}

static void t_forms_check_prefix_letters_and_length_at_the_edge(ctest_t *test) {
    char prefix[161];
    CHECK(test, forms_check_prefix("!~/"));
    CHECK(test, !forms_check_prefix("a b/"));
    CHECK(test, !forms_check_prefix("a\x7F/"));
    CHECK(test, !forms_check_prefix("a\x80/"));
    memset(prefix, 'a', sizeof prefix);
    prefix[159] = '/';
    CHECK(test, editorial_image_prefix_valid(prefix, 160));
    prefix[160] = '/';
    CHECK(test, !editorial_image_prefix_valid(prefix, 161));
}

CTEST_SUITE("editorial_forms_check",
            {"accepts_full_and_empty_forms", t_forms_check_accepts_full_and_empty_forms},
            {"refuses_route_channel_and_enabled_past_the_edge",
             t_forms_check_refuses_route_channel_and_enabled_past_the_edge},
            {"refuses_settings_past_the_edge", t_forms_check_refuses_settings_past_the_edge},
            {"second_language_is_absent_or_two_letters", t_forms_check_second_language_is_absent_or_two_letters},
            {"variant_names_and_count_agree", t_forms_check_variant_names_and_count_agree},
            {"variant_names_hold_only_their_letters", t_forms_check_variant_names_hold_only_their_letters},
            {"removal_holds_nothing_else", t_forms_check_removal_holds_nothing_else},
            {"removal_holds_no_language_or_variant", t_forms_check_removal_holds_no_language_or_variant},
            {"prefix_is_a_path_piece", t_forms_check_prefix_is_a_path_piece},
            {"prefix_refuses_other_paths", t_forms_check_prefix_refuses_other_paths},
            {"star_stands_for_the_path", t_forms_check_star_stands_for_the_path},
            {"every_other_star_is_refused", t_forms_check_every_other_star_is_refused},
            {"an_older_star_is_kept_and_not_set_again", t_forms_check_an_older_star_is_kept_and_not_set_again},
            {"a_star_form_has_160_bytes", t_forms_check_a_star_form_has_160_bytes},
            {"prefix_letters_and_length_at_the_edge", t_forms_check_prefix_letters_and_length_at_the_edge})
