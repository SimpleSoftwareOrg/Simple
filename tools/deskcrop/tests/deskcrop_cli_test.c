#include <stdio.h>
#include <string.h>

#include "apps/desk/root/desk_test_site.h"
#include "ctest/ctest.h"
#include "lib/fmt/playbook/playbook.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/deskcrop/fixture_frame_rgb.h"
#include "tools/deskcrop/fixture_frame_rgba.h"
#include "tools/deskcrop/tests/deskcrop_test_kit.h"

enum {
    DESKCROP_CLI_EXPECTED_MAX = 131072,
    DESKCROP_CLI_LINE_MAX = 512,
    DESKCROP_CLI_PLAYBOOK_MAX = 4096
};

static uint8_t deskcrop_cli_expected[DESKCROP_CLI_EXPECTED_MAX];
static uint8_t deskcrop_cli_digest[PIXCHECK_DIGEST_BYTES];
static char deskcrop_cli_hex[DESKCROP_HASH_HEX_BYTES + 1];
static char deskcrop_cli_expected_line[DESKCROP_CLI_LINE_MAX];
static char deskcrop_cli_rgb_line[DESKCROP_CLI_LINE_MAX];
static char deskcrop_cli_check_line[DESKCROP_CLI_LINE_MAX];
static char deskcrop_cli_relative[DESKCROP_CLI_LINE_MAX];
static char deskcrop_cli_playbook[DESKCROP_CLI_PLAYBOOK_MAX];
static playbook_t deskcrop_cli_book;
static playbook_error_t deskcrop_cli_book_error;
static deskcrop_test_file_info deskcrop_cli_first_info;
static deskcrop_test_file_info deskcrop_cli_second_info;

static bool deskcrop_cli_write_rgb_fixture(void) {
    return deskcrop_test_write_file(0u, "frame.png", deskcrop_fixture_frame_rgb,
                                    deskcrop_fixture_frame_rgb_len);
}

static bool deskcrop_cli_prepare_rect(const deskcrop_rect *rect, size_t *out_length) {
    if (!deskcrop_test_fill_rect(rect, deskcrop_cli_expected, sizeof deskcrop_cli_expected,
                                 out_length)) {
        return false;
    }
    if (!sha256_of(deskcrop_cli_expected, *out_length, deskcrop_cli_digest)) {
        return false;
    }
    deskcrop_test_hex(deskcrop_cli_digest, deskcrop_cli_hex);
    return true;
}

static void deskcrop_cli_prepare_blob(ctest_t *test, const deskcrop_rect *rect,
                                      size_t *out_length) {
    CHECK(test, deskcrop_cli_write_rgb_fixture());
    CHECK(test, deskcrop_cli_prepare_rect(rect, out_length));
    CHECK(test, deskcrop_test_make_dir(0u, "blobs"));
}

static void deskcrop_cli_set_path(ctest_t *test, char **target, uint32_t slot,
                                  const char *relative) {
    char *path = deskcrop_test_path(slot, relative);
    CHECK(test, path != NULL);
    *target = path;
}

static bool deskcrop_cli_copy_site(char *buffer, size_t capacity) {
    if ((size_t)desk_root_test_site_playbook_len + 1u > capacity) {
        return false;
    }
    memcpy(buffer, desk_root_test_site_playbook, (size_t)desk_root_test_site_playbook_len + 1u);
    return true;
}

static bool deskcrop_cli_insert_check(char *text, size_t capacity, const char *screen_name,
                                      const char *check_line) {
    char marker[64];
    int32_t marker_length = snprintf(marker, sizeof marker, "screen %s\n", screen_name);
    char *found;
    size_t prefix_length;
    size_t text_length;
    size_t check_length;
    if (marker_length <= 0 || (size_t)marker_length >= sizeof marker) {
        return false;
    }
    found = strstr(text, marker);
    if (found == NULL) {
        return false;
    }
    prefix_length = (size_t)(found - text) + (size_t)marker_length;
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

static bool deskcrop_cli_replace_control(char *text, size_t capacity, const char *control_line) {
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

static const playbook_check_t *deskcrop_cli_find_check(const playbook_t *book,
                                                       const char *screen_name, uint8_t kind) {
    for (uint8_t index = 0u; index < book->screen_count; index++) {
        if (strcmp(book->screens[index].name, screen_name) == 0) {
            if (book->screens[index].checks[kind].present == 0u) {
                return NULL;
            }
            return &book->screens[index].checks[kind];
        }
    }
    return NULL;
}

static const playbook_control_t *deskcrop_cli_find_control(const playbook_t *book,
                                                           const char *name) {
    for (uint8_t index = 0u; index < book->control_count; index++) {
        if (strcmp(book->controls[index].name, name) == 0) {
            return &book->controls[index];
        }
    }
    return NULL;
}

static void deskcrop_cli_assert_rect(ctest_t *test, const playbook_rect_t *region,
                                     const deskcrop_rect *rect) {
    CHECK_EQ_U64(test, region->pos_x, rect->left);
    CHECK_EQ_U64(test, region->pos_y, rect->top);
    CHECK_EQ_U64(test, region->width, rect->width);
    CHECK_EQ_U64(test, region->height, rect->height);
}

static void deskcrop_cli_assert_found_check(ctest_t *test, const playbook_check_t *found,
                                            const deskcrop_rect *rect) {
    CHECK(test, found != NULL);
    if (found != NULL) {
        deskcrop_cli_assert_rect(test, &found->region, rect);
        CHECK_EQ_MEM(test, found->hash, PIXCHECK_DIGEST_BYTES, deskcrop_cli_digest,
                     PIXCHECK_DIGEST_BYTES);
    }
}

static void deskcrop_cli_assert_found_control(ctest_t *test, const playbook_control_t *found,
                                              const deskcrop_rect *rect, uint32_t tolerance) {
    CHECK(test, found != NULL);
    if (found != NULL) {
        deskcrop_cli_assert_rect(test, &found->region, rect);
        CHECK_EQ_MEM(test, found->crop_hash, PIXCHECK_DIGEST_BYTES, deskcrop_cli_digest,
                     PIXCHECK_DIGEST_BYTES);
        CHECK_EQ_U64(test, found->has_crop, 1u);
        CHECK_EQ_U64(test, found->crop_tol, tolerance);
    }
}

static void deskcrop_cli_parse_check(ctest_t *test, const char *screen_name,
                                     const char *check_line) {
    CHECK(test, deskcrop_cli_copy_site(deskcrop_cli_playbook, sizeof deskcrop_cli_playbook));
    CHECK(test, deskcrop_cli_insert_check(deskcrop_cli_playbook, sizeof deskcrop_cli_playbook,
                                          screen_name, check_line));
    CHECK_EQ_U64(test, playbook_parse(core_str_from_cstr(deskcrop_cli_playbook),
                                      &deskcrop_cli_book, &deskcrop_cli_book_error), PLAYBOOK_OK);
}

static void deskcrop_cli_parse_control(ctest_t *test, const char *control_line) {
    CHECK(test, deskcrop_cli_copy_site(deskcrop_cli_playbook, sizeof deskcrop_cli_playbook));
    CHECK(test, deskcrop_cli_replace_control(deskcrop_cli_playbook, sizeof deskcrop_cli_playbook,
                                              control_line));
    CHECK_EQ_U64(test, playbook_parse(core_str_from_cstr(deskcrop_cli_playbook),
                                      &deskcrop_cli_book, &deskcrop_cli_book_error), PLAYBOOK_OK);
}

static void deskcrop_cli_expect_hash_line(ctest_t *test, const char *screen_name,
                                          const char *rect_text) {
    int32_t written = snprintf(deskcrop_cli_expected_line, sizeof deskcrop_cli_expected_line,
                           "check %s hash %s %s\n", screen_name, rect_text, deskcrop_cli_hex);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_expected_line);
}

static void deskcrop_cli_expect_crop_line(ctest_t *test, const char *screen_name,
                                          const char *rect_text, uint32_t tolerance) {
    int32_t written = snprintf(deskcrop_cli_expected_line, sizeof deskcrop_cli_expected_line,
                           "check %s crop %s %s %u\n", screen_name, rect_text, deskcrop_cli_hex,
                           (unsigned)tolerance);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_expected_line);
}

static void deskcrop_cli_expect_control_field(ctest_t *test, uint32_t tolerance) {
    int32_t written = snprintf(deskcrop_cli_expected_line, sizeof deskcrop_cli_expected_line,
                           "%s:%u\n", deskcrop_cli_hex, (unsigned)tolerance);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_expected_line);
}

static void deskcrop_cli_build_hash_check(ctest_t *test, const char *screen_name,
                                          const char *rect_text) {
    int32_t written = snprintf(deskcrop_cli_check_line, sizeof deskcrop_cli_check_line,
                           "check %s hash %s %s\n", screen_name, rect_text, deskcrop_cli_hex);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_check_line);
}

static void deskcrop_cli_build_crop_check(ctest_t *test, const char *screen_name,
                                          const char *rect_text, uint32_t tolerance) {
    int32_t written = snprintf(deskcrop_cli_check_line, sizeof deskcrop_cli_check_line,
                           "check %s crop %s %s %u\n", screen_name, rect_text, deskcrop_cli_hex,
                           (unsigned)tolerance);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_check_line);
}

static void deskcrop_cli_build_control_line(ctest_t *test, uint32_t tolerance) {
    int32_t written = snprintf(deskcrop_cli_check_line, sizeof deskcrop_cli_check_line,
                           "control title_input 240,180,640,40 %s:%u none Title\n",
                           deskcrop_cli_hex, (unsigned)tolerance);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_check_line);
}

static void deskcrop_cli_blob_relative(ctest_t *test) {
    int32_t written = snprintf(deskcrop_cli_relative, sizeof deskcrop_cli_relative, "blobs/%s",
                           deskcrop_cli_hex);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_cli_relative);
}

static void deskcrop_cli_assert_blob(ctest_t *test, size_t expected_length) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    CHECK(test, deskcrop_test_read_file(5u, deskcrop_cli_relative));
    CHECK_EQ_U64(test, state->read_length, expected_length);
    CHECK_EQ_MEM(test, state->read_buffer, state->read_length, deskcrop_cli_expected,
                 expected_length);
    CHECK(test, deskcrop_test_stat_file(6u, deskcrop_cli_relative, &deskcrop_cli_first_info));
    CHECK_EQ_U64(test, deskcrop_cli_first_info.mode, 0600u);
    CHECK_EQ_U64(test, deskcrop_cli_first_info.size, expected_length);
    CHECK(test, deskcrop_test_directory_has_only(7u, "blobs", deskcrop_cli_hex));
}

static void deskcrop_cli_hash_line_matches_second_path_and_parses(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_rect rect = {100u, 50u, 64u, 48u};
    size_t expected_length = 0u;
    char *arguments[7] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                          "--screen", "title_focused"};
    CHECK(test, deskcrop_cli_write_rgb_fixture());
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    CHECK(test, deskcrop_cli_prepare_rect(&rect, &expected_length));
    deskcrop_cli_expect_hash_line(test, "title_focused", "100,50,64,48");
    CHECK_EQ_I64(test, deskcrop_test_cli(7, arguments), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_cli_expected_line);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_cli_build_hash_check(test, "title_focused", "100,50,64,48");
    deskcrop_cli_parse_check(test, "title_focused", deskcrop_cli_check_line);
    deskcrop_cli_assert_found_check(test, deskcrop_cli_find_check(&deskcrop_cli_book,
                                                                  "title_focused",
                                                                  PLAYBOOK_CHECK_HASH), &rect);
    CHECK_EQ_U64(test, expected_length, 9216u);
}

static void deskcrop_cli_crop_line_writes_blob_pixels_name_and_mode(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_rect rect = {100u, 50u, 64u, 48u};
    size_t expected_length = 0u;
    char *arguments[11] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                           "--screen", "preview_shown", "--tol", "7", "--out", "blobs"};
    deskcrop_cli_prepare_blob(test, &rect, &expected_length);
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    deskcrop_cli_set_path(test, &arguments[10], 4u, "blobs");
    deskcrop_cli_expect_crop_line(test, "preview_shown", "100,50,64,48", 7u);
    CHECK_EQ_I64(test, deskcrop_test_cli(11, arguments), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_cli_expected_line);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_cli_blob_relative(test);
    deskcrop_cli_assert_blob(test, expected_length);
}

static void deskcrop_cli_crop_line_parses_in_playbook(ctest_t *test) {
    deskcrop_rect rect = {100u, 50u, 64u, 48u};
    size_t expected_length = 0u;
    char *arguments[11] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                           "--screen", "preview_shown", "--tol", "7", "--out", "blobs"};
    deskcrop_cli_prepare_blob(test, &rect, &expected_length);
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    deskcrop_cli_set_path(test, &arguments[10], 4u, "blobs");
    CHECK_EQ_I64(test, deskcrop_test_cli(11, arguments), DESKCROP_EXIT_OK);
    deskcrop_cli_build_crop_check(test, "preview_shown", "100,50,64,48", 7u);
    deskcrop_cli_parse_check(test, "preview_shown", deskcrop_cli_check_line);
    const playbook_check_t *found = deskcrop_cli_find_check(&deskcrop_cli_book, "preview_shown",
                                                            PLAYBOOK_CHECK_CROP);
    deskcrop_cli_assert_found_check(test, found, &rect);
    if (found != NULL) {
        CHECK_EQ_U64(test, found->crop_tol, 7u);
    }
    CHECK_EQ_U64(test, expected_length, 9216u);
}

static void deskcrop_cli_second_crop_run_leaves_blob_alone(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_rect rect = {100u, 50u, 64u, 48u};
    size_t expected_length = 0u;
    char *arguments[11] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                           "--screen", "preview_shown", "--tol", "7", "--out", "blobs"};
    deskcrop_cli_prepare_blob(test, &rect, &expected_length);
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    deskcrop_cli_set_path(test, &arguments[10], 4u, "blobs");
    deskcrop_cli_expect_crop_line(test, "preview_shown", "100,50,64,48", 7u);
    CHECK_EQ_I64(test, deskcrop_test_cli(11, arguments), DESKCROP_EXIT_OK);
    deskcrop_cli_blob_relative(test);
    deskcrop_cli_assert_blob(test, expected_length);
    memcpy(deskcrop_cli_rgb_line, state->out_sink.data, state->out_sink.length + 1u);
    CHECK_EQ_I64(test, deskcrop_test_cli(11, arguments), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_cli_rgb_line);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK(test, deskcrop_test_stat_file(0u, deskcrop_cli_relative, &deskcrop_cli_second_info));
    CHECK_EQ_U64(test, deskcrop_cli_second_info.inode, deskcrop_cli_first_info.inode);
    CHECK_EQ_U64(test, deskcrop_cli_second_info.mode, 0600u);
    CHECK_EQ_U64(test, deskcrop_cli_second_info.size, expected_length);
    CHECK(test, deskcrop_test_directory_has_only(0u, "blobs", deskcrop_cli_hex));
}

static void deskcrop_cli_control_crop_ref_writes_blob_and_prints_field(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_rect rect = {240u, 180u, 640u, 40u};
    size_t expected_length = 0u;
    char *arguments[11] = {"deskcrop", "--png", NULL, "--rect", "240,180,640,40",
                           "--control", "title_input", "--tol", "3", "--out", "blobs"};
    deskcrop_cli_prepare_blob(test, &rect, &expected_length);
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    deskcrop_cli_set_path(test, &arguments[10], 4u, "blobs");
    deskcrop_cli_expect_control_field(test, 3u);
    CHECK_EQ_I64(test, deskcrop_test_cli(11, arguments), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_cli_expected_line);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskcrop_cli_blob_relative(test);
    deskcrop_cli_assert_blob(test, expected_length);
}

static void deskcrop_cli_control_crop_ref_parses_in_playbook(ctest_t *test) {
    deskcrop_rect rect = {240u, 180u, 640u, 40u};
    size_t expected_length = 0u;
    char *arguments[11] = {"deskcrop", "--png", NULL, "--rect", "240,180,640,40",
                           "--control", "title_input", "--tol", "3", "--out", "blobs"};
    deskcrop_cli_prepare_blob(test, &rect, &expected_length);
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    deskcrop_cli_set_path(test, &arguments[10], 4u, "blobs");
    CHECK_EQ_I64(test, deskcrop_test_cli(11, arguments), DESKCROP_EXIT_OK);
    deskcrop_cli_build_control_line(test, 3u);
    deskcrop_cli_parse_control(test, deskcrop_cli_check_line);
    deskcrop_cli_assert_found_control(test, deskcrop_cli_find_control(&deskcrop_cli_book,
                                                                      "title_input"), &rect, 3u);
    CHECK_EQ_U64(test, expected_length, 76800u);
}

static void deskcrop_cli_rgba_hash_line_equals_rgb_line(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_rect rect = {100u, 50u, 64u, 48u};
    size_t expected_length = 0u;
    char *arguments[7] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                          "--screen", "title_focused"};
    CHECK(test, deskcrop_cli_write_rgb_fixture());
    CHECK(test, deskcrop_test_write_file(1u, "frame_rgba.png", deskcrop_fixture_frame_rgba,
                                         deskcrop_fixture_frame_rgba_len));
    CHECK(test, deskcrop_cli_prepare_rect(&rect, &expected_length));
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    CHECK_EQ_I64(test, deskcrop_test_cli(7, arguments), DESKCROP_EXIT_OK);
    memcpy(deskcrop_cli_rgb_line, state->out_sink.data, state->out_sink.length + 1u);
    deskcrop_cli_set_path(test, &arguments[2], 1u, "frame_rgba.png");
    CHECK_EQ_I64(test, deskcrop_test_cli(7, arguments), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_cli_rgb_line);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_U64(test, expected_length, 9216u);
}

static void deskcrop_cli_rgba_crop_line_and_blob_equal_rgb(ctest_t *test) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    deskcrop_rect rect = {100u, 50u, 64u, 48u};
    size_t expected_length = 0u;
    char *arguments[9] = {"deskcrop", "--png", NULL, "--rect", "100,50,64,48",
                          "--screen", "preview_shown", "--out", NULL};
    CHECK(test, deskcrop_cli_write_rgb_fixture());
    CHECK(test, deskcrop_test_write_file(1u, "frame_rgba.png", deskcrop_fixture_frame_rgba,
                                         deskcrop_fixture_frame_rgba_len));
    CHECK(test, deskcrop_cli_prepare_rect(&rect, &expected_length));
    CHECK(test, deskcrop_test_make_dir(0u, "blobs_rgb"));
    CHECK(test, deskcrop_test_make_dir(1u, "blobs_rgba"));
    deskcrop_cli_set_path(test, &arguments[2], 0u, "frame.png");
    deskcrop_cli_set_path(test, &arguments[8], 2u, "blobs_rgb");
    CHECK_EQ_I64(test, deskcrop_test_cli(9, arguments), DESKCROP_EXIT_OK);
    memcpy(deskcrop_cli_rgb_line, state->out_sink.data, state->out_sink.length + 1u);
    deskcrop_cli_set_path(test, &arguments[2], 1u, "frame_rgba.png");
    deskcrop_cli_set_path(test, &arguments[8], 3u, "blobs_rgba");
    CHECK_EQ_I64(test, deskcrop_test_cli(9, arguments), DESKCROP_EXIT_OK);
    CHECK_EQ_STR(test, state->out_sink.data, deskcrop_cli_rgb_line);
    CHECK(test, deskcrop_test_directory_has_only(0u, "blobs_rgb", deskcrop_cli_hex));
    CHECK(test, deskcrop_test_directory_has_only(1u, "blobs_rgba", deskcrop_cli_hex));
    CHECK_EQ_U64(test, expected_length, 9216u);
}

CTEST_SUITE("deskcrop_cli",
            {"hash_line_matches_second_path_and_parses",
             deskcrop_cli_hash_line_matches_second_path_and_parses},
            {"crop_line_writes_blob_pixels_name_and_mode",
             deskcrop_cli_crop_line_writes_blob_pixels_name_and_mode},
            {"crop_line_parses_in_playbook", deskcrop_cli_crop_line_parses_in_playbook},
            {"second_crop_run_leaves_blob_alone", deskcrop_cli_second_crop_run_leaves_blob_alone},
            {"control_crop_ref_writes_blob_and_prints_field",
             deskcrop_cli_control_crop_ref_writes_blob_and_prints_field},
            {"control_crop_ref_parses_in_playbook", deskcrop_cli_control_crop_ref_parses_in_playbook},
            {"rgba_hash_line_equals_rgb_line", deskcrop_cli_rgba_hash_line_equals_rgb_line},
            {"rgba_crop_line_and_blob_equal_rgb",
             deskcrop_cli_rgba_crop_line_and_blob_equal_rgb})
