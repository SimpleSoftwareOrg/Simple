#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum { WEIGHT_LINES = 100, WEIGHT_LETTERS = 39, WEIGHT_LETTER_BYTES = 2, WEIGHT_TEXT_BYTES = 8192, WEIGHT_ANSWER_BYTES = 65536, WEIGHT_FREE_BYTES = 4096 };

static const char weight_letter[] = "\xd1\x89";
static char weight_text[WEIGHT_TEXT_BYTES];

static bool weight_open(void) {
    size_t used = 0;
    for (uint32_t line = 0; line < WEIGHT_LINES; line++) {
        for (uint32_t letter = 0; letter < WEIGHT_LETTERS; letter++, used += WEIGHT_LETTER_BYTES) memcpy(weight_text + used, weight_letter, WEIGHT_LETTER_BYTES);
        if (line + 1u < WEIGHT_LINES) memcpy(weight_text + used, "\\n", 2u);
        used += line + 1u < WEIGHT_LINES ? 2u : 0u;
    }
    weight_text[used] = '\0';
    posts_kit_first_text = weight_text;
    return posts_kit_open(0u);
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
