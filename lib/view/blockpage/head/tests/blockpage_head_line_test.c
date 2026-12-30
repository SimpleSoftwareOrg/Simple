#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/head/blockpage_head_line.h"

enum { LINE_TITLE_BYTES = 80 };

static char line_test_room[4096];
static char line_test_words[256];

static const char *line_test_parts(const blockpage_head_line *line) {
    core_buf_t out;
    core_buf_t words;
    if (!core_buf_init(&out, line_test_room, sizeof line_test_room - 1u)) return "";
    if (!core_buf_init(&words, line_test_words, sizeof line_test_words)) return "";
    blockpage_head_line_parts(&out, &words, line);
    line_test_room[core_buf_len(&out)] = '\0';
    return line_test_room;
}

static void line_test_t_the_title_alone(ctest_t *test) {
    blockpage_head_line line = {.title_bytes = LINE_TITLE_BYTES};
    const char *parts = line_test_parts(&line);
    CHECK_EQ_STR(test, parts,
                 ",{\"id\":\"_head\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"_title\"]}"
                 ",{\"id\":\"_title\",\"component\":\"Text\",\"weight\":1,\"text\":{\"@path\":\"/_/title\"}}");
    line.dated = true;
    parts = line_test_parts(&line);
    CHECK(test, strstr(parts, "\"children\":[\"_title\",\"_again_row\"]") != NULL);
    CHECK(test, strstr(parts, "\"id\":\"_again\"") != NULL && strstr(parts, "\"id\":\"_back\"") == NULL);
}

static void line_test_t_the_way_back_stands_above(ctest_t *test) {
    const blockpage_head_line line = {.back_address = core_str_from_cstr("/nights"), .back_says = core_str_from_cstr("All\nnights"),
                                      .title_bytes = LINE_TITLE_BYTES, .dated = true};
    const char *parts = line_test_parts(&line);
    CHECK(test, strstr(parts, "\"children\":[\"_back_row\",\"_again_row\"]") != NULL);
    CHECK(test, strstr(parts, "\"@accessibility\":{\"label\":\"Back to All nights\"}") != NULL);
    CHECK(test, strstr(parts, "\"name\":\"_back./nights\"") != NULL && strstr(parts, "\"text\":\"All nights\"}") != NULL);
    CHECK(test, strstr(parts, "\"id\":\"_head__day\"") != NULL);
}

CTEST_SUITE("blockpage_head_line",
            {"the_title_alone", line_test_t_the_title_alone},
            {"the_way_back_stands_above", line_test_t_the_way_back_stands_above})
