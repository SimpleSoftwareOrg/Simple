#include "apps/factory/image/src/imagesigns.h"
#include "ctest/ctest.h"

enum { SIGNS_ROOM = 64 };

static char signs_room[SIGNS_ROOM];

static bool say(core_buf_t *into, const char *program, const char *output) {
    (void)core_buf_init(into, signs_room, sizeof signs_room);
    return imagesigns_say(into, core_str_from_cstr(program), core_str_from_cstr(output));
}

static void t_every_line_that_has_a_sign_is_said_in_its_order(ctest_t *test) {
    core_buf_t into;
    CHECK(test, say(&into, "claude",
                    "{\"type\":\"system\",\"subtype\":\"init\"}\n{\"type\":\"assistant\",\"error\":\"authentication_failed\"}\n"
                    "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":true}\n"));
    CHECK_EQ_STR(test, signs_room, "login failed ");
}

static void t_a_last_line_without_an_end_counts(ctest_t *test) {
    core_buf_t into;
    CHECK(test, say(&into, "claude", "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false}"));
    CHECK_EQ_STR(test, signs_room, "done ");
}

static void t_the_program_chooses_the_row(ctest_t *test) {
    core_buf_t into;
    CHECK(test, say(&into, "agy", "{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\"}}\n"));
    CHECK_EQ_STR(test, signs_room, "done ");
}

static void t_a_program_without_a_row_and_a_broken_line_are_refused(ctest_t *test) {
    core_buf_t into;
    CHECK(test, !say(&into, "nobody", ""));
    CHECK(test, !say(&into, "claude", "Please log in\n"));
}

static void t_every_sign_has_its_word(ctest_t *test) {
    core_buf_t into;
    CHECK(test, say(&into, "opencode",
                    "{\"type\":\"tool_use\"}\n{\"type\":\"text\"}\n"
                    "{\"type\":\"error\",\"error\":{\"type\":\"provider.quota\"}}\n"));
    CHECK_EQ_STR(test, signs_room, "work answer limit ");
}

static void t_signs_that_do_not_fit_are_refused(ctest_t *test) {
    core_buf_t into;
    (void)core_buf_init(&into, signs_room, sizeof "done");
    CHECK(test, !imagesigns_say(&into, core_str_from_cstr("claude"),
                                core_str_from_cstr("{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false}")));
}

CTEST_SUITE("factory_image_signs", {"every_line_that_has_a_sign_is_said_in_its_order", t_every_line_that_has_a_sign_is_said_in_its_order},
            {"a_last_line_without_an_end_counts", t_a_last_line_without_an_end_counts},
            {"the_program_chooses_the_row", t_the_program_chooses_the_row},
            {"every_sign_has_its_word", t_every_sign_has_its_word}, {"signs_that_do_not_fit_are_refused", t_signs_that_do_not_fit_are_refused},
            {"a_program_without_a_row_and_a_broken_line_are_refused", t_a_program_without_a_row_and_a_broken_line_are_refused})
