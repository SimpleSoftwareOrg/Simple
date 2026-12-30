#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/ds/shwrite/tests/shwrite_kit.h"

enum { MANY_FILES = 40, LIMIT_FILES = 512, MAX_ROOM = 16777216 };

static char g_big[SHWRITE_INPUT + 1];
static core_str_t g_many_words[SHWRITE_WORDS + 1];
static shwrite_said g_many_said;

static void put_two_digits(core_buf_t *buf, size_t num) {
    char digits[2] = {(char)('0' + num / 10u), (char)('0' + num % 10u)};
    core_buf_put(buf, digits, 2);
}

static void t_many_files_in_one_call(ctest_t *test) {
    static char storage[4096];
    core_buf_t buf;
    CHECK(test, shwrite_kit_usual());
    CHECK(test, core_buf_init(&buf, storage, sizeof storage));
    for (size_t index = 0; index < MANY_FILES; index++) {
        core_buf_put_str(&buf, core_str_from_cstr("=== new/f"));
        put_two_digits(&buf, index);
        core_buf_put_str(&buf, core_str_from_cstr("\ntext "));
        put_two_digits(&buf, index);
        core_buf_put_char(&buf, '\n');
    }
    const shwrite_kit_state *state = shwrite_kit_ask_str("write", core_buf_str(&buf));
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, MANY_FILES);
    CHECK_EQ_STR(test, state->said.text, "write: 40 files\n");
    for (size_t index = 0; index < MANY_FILES; index++) {
        const shwrite_change *change = &state->list->changes[index];
        CHECK_EQ_U64(test, change->kind, SHWRITE_FILE);
        CHECK_EQ_U64(test, change->content.len, 8);
    }
}

static void check_refused_zero(ctest_t *test, const char *input, const char *expected) {
    const shwrite_kit_state *state = shwrite_kit_ask("write", input);
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, state->list->count, 0);
    CHECK_EQ_U64(test, state->said.exit_code, 1);
    CHECK_EQ_STR(test, state->said.text, expected);
}

static void t_one_bad_file_changes_nothing(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_refused_zero(test, "=== x\n1\n=== lib\n2\n", "write: lib is a folder\n");
    check_refused_zero(test, "=== x\n1\n=== a.txt/y\n2\n", "write: a.txt/y: a.txt is a file\n");
    check_refused_zero(test, "=== x\n1\n=== x\n2\n", "write: x stands twice\n");
    check_refused_zero(test, "=== x\n1\n=== x/y\n2\n", "write: x/y: x is a file\n");
    const shwrite_kit_state *state = shwrite_kit_ask("write", "=== x\n1\n=== ../y\n2\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, state->list->count, 0);
    CHECK(test, strstr(state->said.text, "line 3") != NULL);
    CHECK(test, strstr(state->said.text, "is no path") != NULL);
}

static void t_every_byte_stays(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("write", "=== a\n=== b/c\none\n\n=== d\nlast");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 3);
    CHECK(test, core_str_eq(shwrite_kit_find("a")->content, core_str_from_cstr("")));
    CHECK(test, core_str_eq(shwrite_kit_find("b/c")->content, core_str_from_cstr("one\n\n")));
    CHECK(test, core_str_eq(shwrite_kit_find("d")->content, core_str_from_cstr("last")));
    static const char raw[] = "=== bin\na\0b\r\nc";
    state = shwrite_kit_ask_str("write", (core_str_t){raw, sizeof raw - 1u});
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("bin")->content.len, 6);
    CHECK(test, memcmp(shwrite_kit_find("bin")->content.ptr, "a\0b\r\nc", 6) == 0);
}

static void check_header_refused(ctest_t *test, const char *input, const char *part) {
    const shwrite_kit_state *state = shwrite_kit_ask("write", input);
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, part) != NULL);
}

static void t_a_line_that_looks_like_a_header(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_refused_zero(test, "=== x\n=== RUN one\n",
                       "write: line 2: \"RUN one\" is no path; if this line belongs to a file, choose another sign: write --mark SIGN\n");
    const shwrite_kit_state *state = shwrite_kit_ask("write|--mark|###", "### x\n=== RUN one\n");
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_DONE);
    CHECK(test, core_str_eq(shwrite_kit_find("x")->content, core_str_from_cstr("=== RUN one\n")));
    check_header_refused(test, "=== x ===\n", "line 1");
    state = shwrite_kit_ask("write|--mark|###", "### x\n### RUN one\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "choose another sign: write --mark SIGN\n") != NULL);
}

static void t_a_full_path_is_shortened(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("write", "=== /tree/n\n1\n=== ./k\n2\n=== /tree/././run.sh\n3\n");
    CHECK(test, state->sound);
    CHECK_EQ_STR(test, state->said.text, "write: 3 files\n");
    CHECK(test, core_str_eq(state->list->changes[0].path, core_str_from_cstr("n")));
    CHECK(test, core_str_eq(state->list->changes[1].path, core_str_from_cstr("k")));
    CHECK(test, core_str_eq(state->list->changes[2].path, core_str_from_cstr("run.sh")));
    CHECK_EQ_U64(test, state->list->changes[2].mode, TREEROWS_EXECUTABLE);
    check_refused_zero(test, "=== n\n1\n=== ./n\n2\n", "write: n stands twice\n");
    check_refused_zero(test, "=== way/n\n1\n", "write: way/n leads through a link or another repository\n");
    check_refused_zero(test, "=== ./way\n1\n", "write: way leads through a link or another repository\n");
    check_header_refused(test, "=== /tree\n1\n", "line 1: \"/tree\" is no path");
    check_header_refused(test, "=== /treen\n1\n", "line 1: \"/treen\" is no path");
    check_header_refused(test, "=== .\n1\n", "line 1: \".\" is no path");
    check_header_refused(test, "=== new/\n1\n", "line 1: \"new/\" is no path");
}

static void t_a_mode_stays(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("write", "=== run.sh\nnew\n=== n\n\n");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("run.sh")->mode, TREEROWS_EXECUTABLE);
    CHECK_EQ_U64(test, shwrite_kit_find("n")->mode, TREEROWS_PLAIN);
}

static void check_refused_with_msg(ctest_t *test, const char *words, core_str_t input) {
    const shwrite_kit_state *state = shwrite_kit_ask_str(words, input);
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, state->said.exit_code, 1);
    CHECK(test, state->said.length > 0);
    CHECK_EQ_U64(test, (uint64_t)(unsigned char)state->said.text[state->said.length - 1u], '\n');
}

static void t_what_names_no_file_is_refused(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_refused_with_msg(test, "write", core_str_from_cstr(""));
    check_refused_with_msg(test, "write", core_str_from_cstr("text\n"));
    check_refused_with_msg(test, "write|x", core_str_from_cstr(""));
    CHECK_EQ_STR(test, shwrite_kit_ask("write|-q", "=== x\n")->said.text, "write: \"-q\" is no option; only --mark SIGN is known\n");
    memset(g_big, 'a', 2035);
    memcpy(g_big, "=== ", 4);
    check_refused_with_msg(test, "write", (core_str_t){g_big, 2035});
}

static void check_store_ok(ctest_t *test, const char *path, bool append, const char *expected) {
    shwrite_save save = {core_str_from_cstr(path), core_str_from_cstr("c\n"), append};
    const shwrite_kit_state *state = shwrite_kit_store("cat", &save);
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_DONE);
    CHECK(test, core_str_eq(shwrite_kit_find(path)->content, core_str_from_cstr(expected)));
}

static void t_store_replaces_and_appends(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_store_ok(test, "no_end", false, "c\n");
    check_store_ok(test, "no_end", true, "a\nbc\n");
    check_store_ok(test, "brand", true, "c\n");
    shwrite_save save = {core_str_from_cstr("lib"), core_str_from_cstr("c\n"), true};
    CHECK_EQ_U64(test, shwrite_kit_store("cat", &save)->answer, SHWRITE_REFUSED);
    save.path = core_str_from_cstr("way");
    CHECK_EQ_U64(test, shwrite_kit_store("cat", &save)->answer, SHWRITE_NOT_OURS);
}

static shwrite_answer ask_many(const char *word, size_t count) {
    for (size_t index = 1; index < count; index++) g_many_words[index] = core_str_from_cstr("a.txt");
    g_many_words[0] = core_str_from_cstr(word);
    shwrite_call call = {.words = g_many_words, .count = count, .place = {"/tree", 5}, .tree = shwrite_kit_port()};
    return shwrite_run(&call, shwrite_kit_list(), &g_many_said);
}

static void t_too_many_words(ctest_t *test) {
    static const char *const own[] = {"write", "replace", "patch"};
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof own / sizeof own[0]; index++) {
        CHECK_EQ_U64(test, ask_many(own[index], SHWRITE_WORDS + 1u), SHWRITE_REFUSED);
        CHECK(test, strstr(g_many_said.text, ": more than 4,096 words\n") != NULL);
        CHECK_EQ_U64(test, ask_many(own[index], SHWRITE_WORDS), SHWRITE_REFUSED);
        CHECK(test, strstr(g_many_said.text, "4,096") == NULL);
    }
    CHECK_EQ_U64(test, ask_many("touch", SHWRITE_WORDS), SHWRITE_DONE);
    CHECK_EQ_U64(test, ask_many("touch", SHWRITE_WORDS + 1u), SHWRITE_NOT_OURS);
    CHECK_EQ_U64(test, g_many_said.length, 0);
    CHECK_EQ_U64(test, ask_many("write", 0), SHWRITE_NOT_OURS);
}

static size_t fill_many(char *storage, size_t cap, size_t count) {
    core_buf_t buf;
    (void)core_buf_init(&buf, storage, cap);
    for (size_t index = 0; index < count; index++) {
        core_buf_put_str(&buf, core_str_from_cstr("=== d/f"));
        core_buf_put_u64(&buf, index);
        core_buf_put_char(&buf, '\n');
    }
    return core_buf_len(&buf);
}

static void t_the_limits_hold(ctest_t *test) {
    static char many[8192];
    CHECK(test, shwrite_kit_usual());
    size_t len = fill_many(many, sizeof many, LIMIT_FILES);
    const shwrite_kit_state *state = shwrite_kit_ask_str("write", (core_str_t){many, len});
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, LIMIT_FILES);
    len = fill_many(many, sizeof many, LIMIT_FILES + 1u);
    state = shwrite_kit_ask_str("write", (core_str_t){many, len});
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    memset(g_big, 'x', 16777202);
    state = shwrite_kit_ask_str("tee|-a|a.txt", (core_str_t){g_big, 16777202});
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("a.txt")->content.len, MAX_ROOM);
    g_big[16777202] = 'y';
    state = shwrite_kit_ask_str("tee|-a|a.txt", (core_str_t){g_big, 16777203});
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
}

static void t_an_input_of_more_than_16_mebibytes(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    memset(g_big, 'x', sizeof g_big);
    memcpy(g_big, "=== x\n", 6);
    CHECK_EQ_U64(test, shwrite_kit_ask_str("write", (core_str_t){g_big, SHWRITE_INPUT})->answer, SHWRITE_DONE);
    const shwrite_kit_state *state = shwrite_kit_ask_str("write", (core_str_t){g_big, SHWRITE_INPUT + 1});
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text, "write: more than 16 MiB\n");
}

CTEST_SUITE("shwrite_write", {"many_files_in_one_call", t_many_files_in_one_call},
            {"one_bad_file_changes_nothing", t_one_bad_file_changes_nothing},
            {"every_byte_stays", t_every_byte_stays},
            {"a_line_that_looks_like_a_header", t_a_line_that_looks_like_a_header},
            {"a_full_path_is_shortened", t_a_full_path_is_shortened},
            {"a_mode_stays", t_a_mode_stays},
            {"too_many_words", t_too_many_words},
            {"what_names_no_file_is_refused", t_what_names_no_file_is_refused},
            {"store_replaces_and_appends", t_store_replaces_and_appends},
            {"the_limits_hold", t_the_limits_hold},
            {"an_input_of_more_than_16_mebibytes", t_an_input_of_more_than_16_mebibytes})
