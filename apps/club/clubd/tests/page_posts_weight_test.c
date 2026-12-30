#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"

enum { WEIGHT_LINES = 100, WEIGHT_LETTERS = 39, WEIGHT_LETTER_BYTES = 2, WEIGHT_EDIT_BYTES = 9216, WEIGHT_ANSWER_BYTES = 65536, WEIGHT_FREE_BYTES = 4096 };

static const char weight_letter[] = "\xd1\x89";
static const char weight_channel[] = "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                     "\"text_max_chars\":4096,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\",\"flags\":0";
static char weight_edit[WEIGHT_EDIT_BYTES];

static bool weight_text(core_buf_t *words) {
    for (uint32_t line = 0; line < WEIGHT_LINES; line++) {
        if (line > 0) core_buf_put_str(words, core_str_from_cstr("\\n"));
        for (uint32_t letter = 0; letter < WEIGHT_LETTERS; letter++) core_buf_put_str(words, core_str_from_cstr(weight_letter));
    }
    core_buf_put_str(words, core_str_from_cstr("\""));
    return !core_buf_overflow(words);
}

static bool weight_open(void) {
    core_buf_t words;
    memset(weight_edit, 0, sizeof weight_edit);
    if (!posts_kit_open(0u) || !posts_kit_call(weight_channel) || !core_buf_init(&words, weight_edit, sizeof weight_edit - 1)) return false;
    core_buf_put_str(&words, core_str_from_cstr("\"action\":\"edit\",\"post_id\":\""));
    core_buf_put_str(&words, core_str_from_cstr(posts_kit_numbers[POSTS_KIT_WAITING]));
    core_buf_put_str(&words, core_str_from_cstr("\",\"text\":\""));
    return weight_text(&words) && posts_kit_call(weight_edit);
}

static uint32_t weight_letters(void) {
    uint32_t count = 0;
    for (const char *place = strstr(page_kit_reply, weight_letter); place != NULL; place = strstr(place + WEIGHT_LETTER_BYTES, weight_letter)) count++;
    return count;
}

static void t_the_page_of_the_longest_post_fits_the_answer(ctest_t *test) {
    CHECK(test, weight_open());
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && posts_kit_fact("state", "needs_a_yes"));
    CHECK(test, weight_letters() >= WEIGHT_LINES * WEIGHT_LETTERS);
    CHECK_EQ_U64(test, strlen(page_kit_reply) <= WEIGHT_ANSWER_BYTES - WEIGHT_FREE_BYTES ? 0u : strlen(page_kit_reply), 0u);
}

CTEST_SUITE("clubd_page_posts_weight", {"the_page_of_the_longest_post_fits_the_answer", t_the_page_of_the_longest_post_fits_the_answer})
