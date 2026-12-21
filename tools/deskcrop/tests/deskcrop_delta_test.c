#include <string.h>

#include "apps/desk/root/desk_test_site.h"
#include "ctest/ctest.h"
#include "lib/fmt/playbook/playbook.h"
#include "tools/deskcrop/fixture_frame_rgb.h"
#include "tools/deskcrop/tests/deskcrop_test_kit.h"

enum {
    DESKCROP_DELTA_LINE_MAX = 512,
    DESKCROP_DELTA_PLAYBOOK_MAX = 4096
};

static char deskcrop_delta_saved_line[DESKCROP_DELTA_LINE_MAX];
static char deskcrop_delta_control_line[DESKCROP_DELTA_LINE_MAX];
static char deskcrop_delta_playbook[DESKCROP_DELTA_PLAYBOOK_MAX];
static playbook_t deskcrop_delta_book;
static playbook_error_t deskcrop_delta_book_error;

static void deskcrop_delta_prepare(ctest_t *test) {
    CHECK(test, deskcrop_test_write_file(0u, "frame.png", deskcrop_fixture_frame_rgb,
                                         deskcrop_fixture_frame_rgb_len));
    CHECK(test, deskcrop_test_make_dir(0u, "blobs"));
}

static int32_t deskcrop_delta_run_crop(ctest_t *test, char *delta_text) {
    char *arguments[13] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                           "--screen", "preview_shown", "--tol", "7", "--out", NULL,
                           "--delta", NULL};
    char *png_path = deskcrop_test_path(0u, "frame.png");
    char *out_path = deskcrop_test_path(4u, "blobs");
    int32_t count = 11;
    CHECK(test, png_path != NULL);
    CHECK(test, out_path != NULL);
    arguments[2] = png_path;
    arguments[10] = out_path;
    if (delta_text != NULL) {
        arguments[12] = delta_text;
        count = 13;
    }
    return deskcrop_test_cli(count, arguments);
}

static int32_t deskcrop_delta_run_control(ctest_t *test, char *delta_text) {
    char *arguments[13] = {"deskcrop", "--png", NULL, "--rect", "240,180,640,40",
                           "--control", "title_input", "--tol", "3", "--out", NULL,
                           "--delta", NULL};
    char *png_path = deskcrop_test_path(0u, "frame.png");
    char *out_path = deskcrop_test_path(4u, "blobs");
    int32_t count = 11;
    CHECK(test, png_path != NULL);
    CHECK(test, out_path != NULL);
    arguments[2] = png_path;
    arguments[10] = out_path;
    if (delta_text != NULL) {
        arguments[12] = delta_text;
        count = 13;
    }
    return deskcrop_test_cli(count, arguments);
}

static void deskcrop_delta_save_line(ctest_t *test, const char *text, size_t length) {
    CHECK(test, length < sizeof deskcrop_delta_saved_line);
    if (length >= sizeof deskcrop_delta_saved_line) {
        return;
    }
    memcpy(deskcrop_delta_saved_line, text, length);
    deskcrop_delta_saved_line[length] = '\0';
}

static void deskcrop_delta_expect_suffix(ctest_t *test, const char *line, const char *suffix) {
    size_t line_length = strlen(line);
    size_t suffix_length = strlen(suffix);
    bool matches = line_length >= suffix_length &&
                   memcmp(line + line_length - suffix_length, suffix, suffix_length) == 0;
    CHECK(test, matches);
}

static bool deskcrop_delta_copy_site(char *buffer, size_t capacity) {
    if ((size_t)desk_root_test_site_playbook_len + 1u > capacity) {
        return false;
    }
    memcpy(buffer, desk_root_test_site_playbook, (size_t)desk_root_test_site_playbook_len + 1u);
    return true;
}

static bool deskcrop_delta_insert_check(char *text, size_t capacity, const char *check_line) {
    const char *marker = "screen preview_shown\n";
    char *found = strstr(text, marker);
    size_t prefix_length;
    size_t text_length;
    size_t check_length;
    if (found == NULL) {
        return false;
    }
    prefix_length = (size_t)(found - text) + strlen(marker);
    text_length = strlen(text);
    check_length = strlen(check_line);
    if (text_length + check_length + 1u > capacity) {
        return false;
    }
    memmove(text + prefix_length + check_length, text + prefix_length,
            text_length - prefix_length + 1u);
    memcpy(text + prefix_length, check_line, check_length);
    return true;
}

static bool deskcrop_delta_build_control_line(char *line, size_t capacity, const char *field,
                                              size_t field_length) {
    const char *prefix = "control title_input 240,180,640,40 ";
    const char *suffix = " none Title\n";
    size_t prefix_length = strlen(prefix);
    size_t suffix_length = strlen(suffix);
    size_t value_length;
    if (field_length == 0u || field[field_length - 1u] != '\n') {
        return false;
    }
    value_length = field_length - 1u;
    if (prefix_length + value_length + suffix_length + 1u > capacity) {
        return false;
    }
    memcpy(line, prefix, prefix_length);
    memcpy(line + prefix_length, field, value_length);
    memcpy(line + prefix_length + value_length, suffix, suffix_length + 1u);
    return true;
}

static bool deskcrop_delta_replace_control(char *text, size_t capacity, const char *control_line) {
    const char *old_line = "control title_input 240,180,640,40 none none Title\n";
    char *found = strstr(text, old_line);
    size_t prefix_length;
    size_t old_length;
    size_t new_length;
    size_t text_length;
    size_t suffix_length;
    if (found == NULL) {
        return false;
    }
    prefix_length = (size_t)(found - text);
    old_length = strlen(old_line);
    new_length = strlen(control_line);
    text_length = strlen(text);
    suffix_length = text_length - prefix_length - old_length;
    if (prefix_length + new_length + suffix_length + 1u > capacity) {
        return false;
    }
    memmove(text + prefix_length + new_length, text + prefix_length + old_length,
            suffix_length + 1u);
    memcpy(text + prefix_length, control_line, new_length);
    return true;
}

static const playbook_check_t *deskcrop_delta_find_check(const playbook_t *book,
                                                         const char *screen_name) {
    for (uint8_t index = 0u; index < book->screen_count; index++) {
        if (strcmp(book->screens[index].name, screen_name) == 0) {
            if (book->screens[index].checks[PLAYBOOK_CHECK_CROP].present == 0u) {
                return NULL;
            }
            return &book->screens[index].checks[PLAYBOOK_CHECK_CROP];
        }
    }
    return NULL;
}

static const playbook_control_t *deskcrop_delta_find_control(const playbook_t *book,
                                                             const char *name) {
    for (uint8_t index = 0u; index < book->control_count; index++) {
        if (strcmp(book->controls[index].name, name) == 0) {
            return &book->controls[index];
        }
    }
    return NULL;
}

static void deskcrop_delta_parse_check(ctest_t *test, const char *check_line, uint32_t tolerance,
                                       uint32_t delta) {
    const playbook_check_t *found;
    CHECK(test, deskcrop_delta_copy_site(deskcrop_delta_playbook,
                                         sizeof deskcrop_delta_playbook));
    CHECK(test, deskcrop_delta_insert_check(deskcrop_delta_playbook,
                                            sizeof deskcrop_delta_playbook, check_line));
    CHECK_EQ_U64(test, playbook_parse(core_str_from_cstr(deskcrop_delta_playbook),
                                      &deskcrop_delta_book, &deskcrop_delta_book_error),
                 PLAYBOOK_OK);
    found = deskcrop_delta_find_check(&deskcrop_delta_book, "preview_shown");
    CHECK(test, found != NULL);
    if (found != NULL) {
        CHECK_EQ_U64(test, found->crop_tol, tolerance);
        CHECK_EQ_U64(test, found->crop_delta, delta);
    }
}

static void deskcrop_delta_parse_control(ctest_t *test, const char *field, uint32_t delta) {
    const playbook_control_t *found;
    CHECK(test, deskcrop_delta_build_control_line(deskcrop_delta_control_line,
                                                  sizeof deskcrop_delta_control_line,
                                                  field, strlen(field)));
    CHECK(test, deskcrop_delta_copy_site(deskcrop_delta_playbook,
                                         sizeof deskcrop_delta_playbook));
    CHECK(test, deskcrop_delta_replace_control(deskcrop_delta_playbook,
                                               sizeof deskcrop_delta_playbook,
                                               deskcrop_delta_control_line));
    CHECK_EQ_U64(test, playbook_parse(core_str_from_cstr(deskcrop_delta_playbook),
                                      &deskcrop_delta_book, &deskcrop_delta_book_error),
                 PLAYBOOK_OK);
    found = deskcrop_delta_find_control(&deskcrop_delta_book, "title_input");
    CHECK(test, found != NULL);
    if (found != NULL) {
        CHECK_EQ_U64(test, found->has_crop, 1u);
        CHECK_EQ_U64(test, found->crop_tol, 3u);
        CHECK_EQ_U64(test, found->crop_delta, delta);
    }
}

static void deskcrop_delta_zero_crop_line_unchanged(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_delta_prepare(test);
    CHECK_EQ_I64(test, deskcrop_delta_run_crop(test, NULL), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_delta_save_line(test, state->out_sink.data, state->out_sink.length);
    deskcrop_delta_expect_suffix(test, deskcrop_delta_saved_line, " 7\n");
    CHECK_EQ_I64(test, deskcrop_delta_run_crop(test, "0"), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_delta_saved_line);
    deskcrop_delta_parse_check(test, state->out_sink.data, 7u, 0u);
}

static void deskcrop_delta_one_crop_line_parses(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_delta_prepare(test);
    CHECK_EQ_I64(test, deskcrop_delta_run_crop(test, "1"), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_delta_expect_suffix(test, state->out_sink.data, " 7 1\n");
    deskcrop_delta_parse_check(test, state->out_sink.data, 7u, 1u);
}

static void deskcrop_delta_255_crop_line_parses(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_delta_prepare(test);
    CHECK_EQ_I64(test, deskcrop_delta_run_crop(test, "255"), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_delta_expect_suffix(test, state->out_sink.data, " 7 255\n");
    deskcrop_delta_parse_check(test, state->out_sink.data, 7u, 255u);
}

static void deskcrop_delta_zero_control_field_unchanged(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_delta_prepare(test);
    CHECK_EQ_I64(test, deskcrop_delta_run_control(test, NULL), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_delta_save_line(test, state->out_sink.data, state->out_sink.length);
    deskcrop_delta_expect_suffix(test, deskcrop_delta_saved_line, ":3\n");
    CHECK_EQ_I64(test, deskcrop_delta_run_control(test, "0"), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_delta_saved_line);
    deskcrop_delta_parse_control(test, state->out_sink.data, 0u);
}

static void deskcrop_delta_one_control_field_parses(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_delta_prepare(test);
    CHECK_EQ_I64(test, deskcrop_delta_run_control(test, "1"), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_delta_expect_suffix(test, state->out_sink.data, ":3:1\n");
    deskcrop_delta_parse_control(test, state->out_sink.data, 1u);
}

static void deskcrop_delta_255_control_field_parses(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_delta_prepare(test);
    CHECK_EQ_I64(test, deskcrop_delta_run_control(test, "255"), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_delta_expect_suffix(test, state->out_sink.data, ":3:255\n");
    deskcrop_delta_parse_control(test, state->out_sink.data, 255u);
}

CTEST_SUITE("deskcrop_delta",
            {"zero_crop_line_unchanged", deskcrop_delta_zero_crop_line_unchanged},
            {"one_crop_line_parses", deskcrop_delta_one_crop_line_parses},
            {"255_crop_line_parses", deskcrop_delta_255_crop_line_parses},
            {"zero_control_field_unchanged", deskcrop_delta_zero_control_field_unchanged},
            {"one_control_field_parses", deskcrop_delta_one_control_field_parses},
            {"255_control_field_parses", deskcrop_delta_255_control_field_parses})
