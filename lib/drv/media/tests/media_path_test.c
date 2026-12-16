#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static void check_shape(ctest_t *test, const char *text, media_path want) {
    media_path path;
    media_route route = media_path_parse(mediakit_bytes(text), strlen(text), &path);
    CHECK_EQ_U64(test, route, want.route);
    CHECK_EQ_U64(test, path.route, want.route);
    CHECK_EQ_U64(test, path.number, want.number);
    CHECK_EQ_U64(test, path.part, want.part);
}

static void check_route(ctest_t *test, const char *text, media_route route, uint32_t number) {
    check_shape(test, text, (media_path){.route = route, .number = number, .part = 0});
}

static void check_part(ctest_t *test, const char *text, uint32_t number, uint32_t part) {
    check_shape(test, text, (media_path){.route = MEDIA_ROUTE_PART, .number = number, .part = part});
}

static void check_not_found(ctest_t *test, const char *text) {
    check_shape(test, text, (media_path){.route = MEDIA_ROUTE_NONE, .number = 0, .part = 0});
}

static void t_the_eight_shapes_are_found(ctest_t *test) {
    check_route(test, "/media", MEDIA_ROUTE_PAGE, 0);
    check_route(test, "/media/app.js", MEDIA_ROUTE_SCRIPT, 0);
    check_route(test, "/media/open", MEDIA_ROUTE_OPEN, 0);
    check_part(test, "/media/17/3", 17, 3);
    check_route(test, "/media/17/done", MEDIA_ROUTE_DONE, 17);
    check_route(test, "/media/17", MEDIA_ROUTE_ITEM, 17);
    check_route(test, "/media/export/17", MEDIA_ROUTE_EXPORT, 17);
    check_route(test, "/media/17/original", MEDIA_ROUTE_ORIGINAL, 17);
}

static void t_route_numbers_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MEDIA_ROUTE_NONE, 0);
    CHECK_EQ_U64(test, MEDIA_ROUTE_PAGE, 1);
    CHECK_EQ_U64(test, MEDIA_ROUTE_SCRIPT, 2);
    CHECK_EQ_U64(test, MEDIA_ROUTE_OPEN, 3);
    CHECK_EQ_U64(test, MEDIA_ROUTE_PART, 4);
    CHECK_EQ_U64(test, MEDIA_ROUTE_DONE, 5);
    CHECK_EQ_U64(test, MEDIA_ROUTE_ITEM, 6);
    CHECK_EQ_U64(test, MEDIA_ROUTE_EXPORT, 7);
    CHECK_EQ_U64(test, MEDIA_ROUTE_ORIGINAL, 8);
}

static void t_an_original_is_a_numbered_item_and_one_word(ctest_t *test) {
    check_route(test, "/media/4294967295/original", MEDIA_ROUTE_ORIGINAL, 4294967295u);
    check_not_found(test, "/media/0/original");
    check_not_found(test, "/media/original");
    check_not_found(test, "/media/17/Original");
    check_not_found(test, "/media/17/original/");
    check_not_found(test, "/media/17/original/1");
    check_not_found(test, "/media/17/originals");
    check_not_found(test, "/media/17//original");
    check_not_found(test, "/media/export/17/original");
}

static void t_numbers_run_from_one_to_the_largest_u32(ctest_t *test) {
    check_route(test, "/media/1", MEDIA_ROUTE_ITEM, 1);
    check_route(test, "/media/4294967295", MEDIA_ROUTE_ITEM, 4294967295u);
    check_route(test, "/media/4294967295/done", MEDIA_ROUTE_DONE, 4294967295u);
    check_route(test, "/media/999999999", MEDIA_ROUTE_ITEM, 999999999u);
    check_not_found(test, "/media/0");
    check_not_found(test, "/media/4294967296");
    check_not_found(test, "/media/9999999999");
    check_not_found(test, "/media/10000000000");
    check_not_found(test, "/media/0/1");
    check_not_found(test, "/media/0/done");
}

static void t_parts_run_from_zero_to_sixty_three(ctest_t *test) {
    check_part(test, "/media/5/0", 5, 0);
    check_part(test, "/media/5/63", 5, 63);
    check_part(test, "/media/5/10", 5, 10);
    check_not_found(test, "/media/5/64");
    check_not_found(test, "/media/5/100");
    check_not_found(test, "/media/5/4294967296");
}

static void t_a_leading_zero_is_not_found(ctest_t *test) {
    check_not_found(test, "/media/01");
    check_not_found(test, "/media/007/done");
    check_not_found(test, "/media/5/00");
    check_not_found(test, "/media/5/01");
    check_not_found(test, "/media/00");
}

static void t_signs_and_empty_digits_are_not_found(ctest_t *test) {
    check_not_found(test, "/media/+5");
    check_not_found(test, "/media/-5");
    check_not_found(test, "/media/5a");
    check_not_found(test, "/media/5/a");
    check_not_found(test, "/media/5/+1");
    check_not_found(test, "/media/ 5");
    check_not_found(test, "/media/:5");
    check_not_found(test, "/media/5/:");
}

static void t_escapes_dots_and_double_slashes_are_not_found(ctest_t *test) {
    check_not_found(test, "/media/%31");
    check_not_found(test, "/media/open%20");
    check_not_found(test, "/media/./5");
    check_not_found(test, "/media/../5");
    check_not_found(test, "/media/5/..");
    check_not_found(test, "/media/5/.");
    check_not_found(test, "/media//5");
    check_not_found(test, "//media/5");
    check_not_found(test, "/media/5//done");
    check_not_found(test, "/media/app%2Ejs");
}

static void t_queries_fragments_and_trailing_slashes_are_not_found(ctest_t *test) {
    check_not_found(test, "/media?x=1");
    check_not_found(test, "/media/app.js?v=2");
    check_not_found(test, "/media/5#top");
    check_not_found(test, "/media/");
    check_not_found(test, "/media/open/");
    check_not_found(test, "/media/5/");
    check_not_found(test, "/media/5/done/");
    check_not_found(test, "/media/5/3/");
}

static void t_other_words_and_depths_are_not_found(ctest_t *test) {
    check_not_found(test, "");
    check_not_found(test, "/");
    check_not_found(test, "/medi");
    check_not_found(test, "/medias");
    check_not_found(test, "/MEDIA");
    check_not_found(test, "/Media/open");
    check_not_found(test, "/media/OPEN");
    check_not_found(test, "/media/Done");
    check_not_found(test, "/media/5/DONE");
    check_not_found(test, "/media/app.jsx");
    check_not_found(test, "/media/app");
    check_not_found(test, "/media/open/5");
    check_not_found(test, "/media/5/3/1");
    check_not_found(test, "/media/5/done/1");
    check_not_found(test, "/media/done");
    check_not_found(test, "media");
    check_not_found(test, "/x/media/5");
}

static void t_an_export_has_one_number_and_nothing_else(ctest_t *test) {
    check_route(test, "/media/export/1", MEDIA_ROUTE_EXPORT, 1);
    check_route(test, "/media/export/4294967295", MEDIA_ROUTE_EXPORT, 4294967295u);
    check_not_found(test, "/media/export");
    check_not_found(test, "/media/export/");
    check_not_found(test, "/media/export/0");
    check_not_found(test, "/media/export/01");
    check_not_found(test, "/media/export/4294967296");
    check_not_found(test, "/media/export/17/");
    check_not_found(test, "/media/export/17/1");
    check_not_found(test, "/media/export/17/done");
    check_not_found(test, "/media/export/x");
    check_not_found(test, "/media/export//17");
    check_not_found(test, "/media/Export/17");
    check_not_found(test, "/media/exports/17");
    check_not_found(test, "/media/17/export");
}

static void t_a_null_argument_is_not_found(ctest_t *test) {
    media_path path = {.route = MEDIA_ROUTE_PAGE, .number = 7, .part = 7};
    CHECK_EQ_U64(test, media_path_parse(NULL, 6, &path), MEDIA_ROUTE_NONE);
    CHECK_EQ_U64(test, path.route, MEDIA_ROUTE_NONE);
    CHECK_EQ_U64(test, path.number, 0);
    CHECK_EQ_U64(test, media_path_parse(mediakit_bytes("/media"), 6, NULL), MEDIA_ROUTE_NONE);
}

static void t_a_refused_path_leaves_no_number(ctest_t *test) {
    check_not_found(test, "/media/12/64");
    check_not_found(test, "/media/12/x");
}

static void t_the_length_given_is_the_whole_path(ctest_t *test) {
    media_path path;
    CHECK_EQ_U64(test, media_path_parse(mediakit_bytes("/media/12345"), 9, &path), MEDIA_ROUTE_ITEM);
    CHECK_EQ_U64(test, path.number, 12);
    CHECK_EQ_U64(test, media_path_parse(mediakit_bytes("/media/open"), 10, &path), MEDIA_ROUTE_NONE);
}

CTEST_SUITE("media_path",
            {"the_eight_shapes_are_found", t_the_eight_shapes_are_found},
            {"route_numbers_are_pinned", t_route_numbers_are_pinned},
            {"an_original_is_a_numbered_item_and_one_word", t_an_original_is_a_numbered_item_and_one_word},
            {"numbers_run_from_one_to_the_largest_u32", t_numbers_run_from_one_to_the_largest_u32},
            {"parts_run_from_zero_to_sixty_three", t_parts_run_from_zero_to_sixty_three},
            {"a_leading_zero_is_not_found", t_a_leading_zero_is_not_found},
            {"signs_and_empty_digits_are_not_found", t_signs_and_empty_digits_are_not_found},
            {"escapes_dots_and_double_slashes_are_not_found", t_escapes_dots_and_double_slashes_are_not_found},
            {"queries_fragments_and_trailing_slashes_are_not_found", t_queries_fragments_and_trailing_slashes_are_not_found},
            {"other_words_and_depths_are_not_found", t_other_words_and_depths_are_not_found},
            {"an_export_has_one_number_and_nothing_else", t_an_export_has_one_number_and_nothing_else},
            {"a_null_argument_is_not_found", t_a_null_argument_is_not_found},
            {"a_refused_path_leaves_no_number", t_a_refused_path_leaves_no_number},
            {"the_length_given_is_the_whole_path", t_the_length_given_is_the_whole_path})
