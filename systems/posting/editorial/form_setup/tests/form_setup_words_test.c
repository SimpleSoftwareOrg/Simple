#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/form_setup/form_setup_words.h"

static const char *form_words_of(const posting_route_form *form, const char *lang) {
    static char room[512];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    form_setup_words(&text, form, lang);
    return room;
}

static void t_parts_languages_and_pictures_are_named(ctest_t *test) {
    posting_route_form form = {.parts = 3u, .date_style = 1u, .image_max = 2u};
    CHECK_EQ_STR(test, form_words_of(&form, "de"),
                 "title, long date, no prices, de, at most 2 pictures");
    form.parts = 64u;
    form.image_max = 1u;
    form.variant_count = 1u;
    memcpy(form.variants, "square", 7u);
    memcpy(form.lang_two, "bg", 2u);
    CHECK_EQ_STR(test, form_words_of(&form, "en"),
                 "prices, English and Bulgarian, at most 1 picture, only square");
}

static void t_a_stored_count_past_four_names_no_pictures_order(ctest_t *test) {
    posting_route_form form = {.image_max = 1u, .variant_count = 200u};
    CHECK_EQ_STR(test, form_words_of(&form, "bg"), "an empty text, Bulgarian, at most 1 picture");
}

static const char *form_words_ahead(uint32_t fresh, uint32_t anew) {
    static char room[512];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    form_setup_ahead_words(&text, fresh, anew);
    return room;
}

static void t_the_drafts_that_follow_are_counted_in_words(ctest_t *test) {
    CHECK_EQ_STR(test, form_words_ahead(0u, 0u), "");
    CHECK_EQ_STR(test, form_words_ahead(1u, 0u), "1 new draft is written in the next seconds.\n");
    CHECK_EQ_STR(test, form_words_ahead(0u, 1u), "1 draft is written anew in the next seconds.\n");
    CHECK_EQ_STR(test, form_words_ahead(2u, 23u), "2 new drafts are written in the next seconds.\n"
                                                  "23 drafts are written anew in the next seconds.\n");
}

CTEST_SUITE("form_setup_words",
            {"parts_languages_and_pictures_are_named", t_parts_languages_and_pictures_are_named},
            {"the_drafts_that_follow_are_counted_in_words", t_the_drafts_that_follow_are_counted_in_words},
            {"a_stored_count_past_four_names_no_pictures_order", t_a_stored_count_past_four_names_no_pictures_order})
