#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/deskcrop/fixture_bad_png.h"
#include "tools/deskcrop/fixture_frame_rgb.h"
#include "tools/deskcrop/fixture_frame_small.h"
#include "tools/deskcrop/tests/deskcrop_test_kit.h"

static char *const deskcrop_refusal_bad_names[] = {
    "ab",
    "Abc",
    "1abc",
    "abc-def",
    "a b",
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
};

static char *const deskcrop_refusal_bad_rects[] = {
    "0,0,0,10",
    "0,0,10,0",
    "1270,0,20,10",
    "0,790,10,20",
    "1280,0,1,1",
    "0,800,1,1",
    "1,2,3",
    "1,2,3,4,5",
    "01,2,3,4",
    "1,2,3,4,",
    "1,2,-3,4"
};

static char deskcrop_refusal_long_option[] =
    "--xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxx";

static uint8_t deskcrop_refusal_expected[4096];
static uint8_t deskcrop_refusal_digest[PIXCHECK_DIGEST_BYTES];
static char deskcrop_refusal_hex[DESKCROP_HASH_HEX_BYTES + 1];
static char deskcrop_refusal_relative[256];

static bool deskcrop_refusal_single_line(const char *text, size_t length) {
    if (length == 0u || text[length - 1u] != '\n') {
        return false;
    }
    if (length == 1u) {
        return true;
    }
    return memchr(text, '\n', length - 1u) == NULL;
}

static void deskcrop_refusal_run(ctest_t *test, int32_t count, char **arguments,
                                 const char *needle) {
    deskcrop_test_state *state = deskcrop_test_state_get();
    int32_t code = deskcrop_test_cli(count, arguments);
    CHECK_EQ_I64(test, code, DESKCROP_EXIT_ERROR);
    CHECK_EQ_U64(test, state->out_sink.length, 0u);
    CHECK(test, state->err_sink.length > 0u);
    CHECK(test, deskcrop_refusal_single_line(state->err_sink.data, state->err_sink.length));
    CHECK(test, strstr(state->err_sink.data, needle) != NULL);
}

static char *deskcrop_refusal_write_rgb(void) {
    if (!deskcrop_test_write_file(0u, "frame.png", deskcrop_fixture_frame_rgb,
                                  deskcrop_fixture_frame_rgb_len)) {
        return NULL;
    }
    return deskcrop_test_path(0u, "frame.png");
}

static void deskcrop_refusal_set_blobs(ctest_t *test, char **target) {
    char *path = deskcrop_test_path(4u, "blobs");
    CHECK(test, path != NULL);
    *target = path;
}

static void deskcrop_refusal_run_png(ctest_t *test, char *png_path, const char *needle) {
    char *arguments[7] = {"deskcrop", "--png", png_path, "--rect", "10,10,10,10",
                          "--screen", "valid_name"};
    deskcrop_refusal_run(test, 7, arguments, needle);
}

static void deskcrop_refusal_missing_required_options(ctest_t *test) {
    char *missing_png[5] = {"deskcrop", "--rect", "10,10,10,10", "--screen", "valid_name"};
    char *missing_rect[5] = {"deskcrop", "--png", "frame.png", "--screen", "valid_name"};
    char *missing_target[5] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10"};
    deskcrop_refusal_run(test, 5, missing_png, "missing --png");
    deskcrop_refusal_run(test, 5, missing_rect, "missing --rect");
    deskcrop_refusal_run(test, 5, missing_target, "missing --screen or --control");
}

static void deskcrop_refusal_bad_option_syntax(ctest_t *test) {
    char *extra[8] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                      "--screen", "valid_name", "--bogus"};
    char *no_value[2] = {"deskcrop", "--png"};
    char *twice[10] = {"deskcrop", "--png", "one.png", "--png", "two.png", "--rect",
                       "10,10,10,10", "--screen", "valid_name"};
    char *empty[7] = {"deskcrop", "--png", "", "--rect", "10,10,10,10", "--screen", "valid_name"};
    char *long_option[2] = {"deskcrop", deskcrop_refusal_long_option};
    deskcrop_refusal_run(test, 8, extra, "unknown option");
    deskcrop_refusal_run(test, 2, long_option, "argument text is too long");
    deskcrop_refusal_run(test, 2, no_value, "missing value for --png");
    deskcrop_refusal_run(test, 10, twice, "option given twice: --png");
    deskcrop_refusal_run(test, 7, empty, "empty value for --png");
}

static void deskcrop_refusal_invalid_tolerance(ctest_t *test) {
    static char *const bad_values[] = {"101", "1000", "-1", "01", "abc"};
    char *arguments[9] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                          "--screen", "valid_name", "--tol", NULL};
    for (size_t index = 0u; index < sizeof bad_values / sizeof bad_values[0]; index++) {
        arguments[8] = bad_values[index];
        deskcrop_refusal_run(test, 9, arguments, "invalid --tol value");
    }
}

static void deskcrop_refusal_invalid_delta(ctest_t *test) {
    static char *const bad_values[] = {"256", "1000", "-1", "01", "abc"};
    char *arguments[11] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                           "--screen", "valid_name", "--out", "blobs", "--delta", NULL};
    for (size_t index = 0u; index < sizeof bad_values / sizeof bad_values[0]; index++) {
        arguments[10] = bad_values[index];
        deskcrop_refusal_run(test, 11, arguments, "invalid --delta value");
    }
}

static void deskcrop_refusal_delta_twice_and_hash_line(ctest_t *test) {
    char *twice[13] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                       "--screen", "valid_name", "--out", "blobs", "--delta", "1",
                       "--delta", "2"};
    char *hash_line[9] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                          "--screen", "valid_name", "--delta", "1"};
    char *hash_zero[9] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                          "--screen", "valid_name", "--delta", "0"};
    deskcrop_refusal_run(test, 13, twice, "option given twice: --delta");
    deskcrop_refusal_run(test, 9, hash_line, "--delta requires --out or --control");
    deskcrop_refusal_run(test, 9, hash_zero, "--delta requires --out or --control");
}

static void deskcrop_refusal_invalid_screen_names(ctest_t *test) {
    char *arguments[7] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                          "--screen", NULL};
    for (size_t index = 0u; index < sizeof deskcrop_refusal_bad_names /
                                         sizeof deskcrop_refusal_bad_names[0]; index++) {
        arguments[6] = deskcrop_refusal_bad_names[index];
        deskcrop_refusal_run(test, 7, arguments, "invalid --screen name");
    }
}

static void deskcrop_refusal_invalid_control_names(ctest_t *test) {
    char *arguments[7] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                          "--control", NULL};
    for (size_t index = 0u; index < sizeof deskcrop_refusal_bad_names /
                                         sizeof deskcrop_refusal_bad_names[0]; index++) {
        arguments[6] = deskcrop_refusal_bad_names[index];
        deskcrop_refusal_run(test, 7, arguments, "invalid --control name");
    }
}

static void deskcrop_refusal_invalid_rectangles(ctest_t *test) {
    char *arguments[7] = {"deskcrop", "--png", "frame.png", "--rect", NULL,
                          "--screen", "valid_name"};
    for (size_t index = 0u; index < sizeof deskcrop_refusal_bad_rects /
                                         sizeof deskcrop_refusal_bad_rects[0]; index++) {
        arguments[4] = deskcrop_refusal_bad_rects[index];
        deskcrop_refusal_run(test, 7, arguments, "invalid --rect value");
    }
}

static void deskcrop_refusal_missing_and_directory_png(ctest_t *test) {
    char *missing_path;
    char *directory_path;
    CHECK(test, deskcrop_test_write_file(0u, "frame.png", deskcrop_fixture_frame_rgb,
                                         deskcrop_fixture_frame_rgb_len));
    missing_path = deskcrop_test_path(1u, "absent.png");
    CHECK(test, missing_path != NULL);
    deskcrop_refusal_run_png(test, missing_path, "PNG file not found");
    CHECK(test, deskcrop_test_make_dir(0u, "pngdir"));
    directory_path = deskcrop_test_path(2u, "pngdir");
    CHECK(test, directory_path != NULL);
    deskcrop_refusal_run_png(test, directory_path, "PNG path is not a regular file");
}

static void deskcrop_refusal_oversized_bad_and_wrong_frame_png(ctest_t *test) {
    char *png_path = deskcrop_test_path(0u, "big.png");
    CHECK(test, png_path != NULL);
    CHECK(test, deskcrop_test_write_zeros(1u, "big.png", (size_t)DESKCROP_INPUT_MAX + 1u));
    deskcrop_refusal_run_png(test, png_path, "PNG file is larger than 1048576 bytes");
    png_path = deskcrop_test_path(0u, "bad.png");
    CHECK(test, png_path != NULL);
    CHECK(test, deskcrop_test_write_file(1u, "bad.png", deskcrop_fixture_bad_png,
                                         deskcrop_fixture_bad_png_len));
    deskcrop_refusal_run_png(test, png_path, "invalid PNG");
    png_path = deskcrop_test_path(0u, "small.png");
    CHECK(test, png_path != NULL);
    CHECK(test, deskcrop_test_write_file(1u, "small.png", deskcrop_fixture_frame_small,
                                         deskcrop_fixture_frame_small_len));
    deskcrop_refusal_run_png(test, png_path, "frame is not 1280x800");
}

static void deskcrop_refusal_output_directory_errors(ctest_t *test) {
    char *png_path = deskcrop_refusal_write_rgb();
    char *missing_out;
    char *not_dir;
    char *arguments[9] = {"deskcrop", "--png", NULL, "--rect", "10,10,10,10",
                          "--screen", "valid_name", "--out", NULL};
    CHECK(test, png_path != NULL);
    arguments[2] = png_path;
    missing_out = deskcrop_test_path(1u, "absent_out");
    CHECK(test, missing_out != NULL);
    arguments[8] = missing_out;
    deskcrop_refusal_run(test, 9, arguments, "output directory does not exist");
    CHECK(test, deskcrop_test_write_file(1u, "not_dir", "x", 1u));
    not_dir = deskcrop_test_path(2u, "not_dir");
    CHECK(test, not_dir != NULL);
    arguments[8] = not_dir;
    deskcrop_refusal_run(test, 9, arguments, "output directory is not a directory");
}

static void deskcrop_refusal_existing_blob_different_is_unchanged(ctest_t *test) {
    deskcrop_rect rect = {10u, 10u, 10u, 10u};
    char *png_path = deskcrop_refusal_write_rgb();
    char *arguments[9] = {"deskcrop", "--png", NULL, "--rect", "10,10,10,10",
                          "--screen", "valid_name", "--out", "blobs"};
    deskcrop_test_state *state = deskcrop_test_state_get();
    size_t expected_length = 0u;
    int32_t written;
    CHECK(test, png_path != NULL);
    arguments[2] = png_path;
    deskcrop_refusal_set_blobs(test, &arguments[8]);
    CHECK(test, deskcrop_test_make_dir(6u, "blobs"));
    CHECK(test, deskcrop_test_fill_rect(&rect, deskcrop_refusal_expected,
                                        sizeof deskcrop_refusal_expected, &expected_length));
    CHECK(test, sha256_of(deskcrop_refusal_expected, expected_length, deskcrop_refusal_digest));
    deskcrop_test_hex(deskcrop_refusal_digest, deskcrop_refusal_hex);
    written = snprintf(deskcrop_refusal_relative, sizeof deskcrop_refusal_relative, "blobs/%s",
                       deskcrop_refusal_hex);
    CHECK(test, written > 0 && (size_t)written < sizeof deskcrop_refusal_relative);
    CHECK(test, deskcrop_test_write_file(1u, deskcrop_refusal_relative, "wrong", 5u));
    deskcrop_refusal_run(test, 9, arguments, "blob already exists with different bytes");
    CHECK(test, deskcrop_test_read_file(1u, deskcrop_refusal_relative));
    CHECK_EQ_U64(test, state->read_length, 5u);
    CHECK_EQ_MEM(test, state->read_buffer, state->read_length, "wrong", 5u);
    CHECK(test, deskcrop_test_directory_has_only(0u, "blobs", deskcrop_refusal_hex));
}

CTEST_SUITE("deskcrop_refusal",
            {"missing_required_options", deskcrop_refusal_missing_required_options},
            {"bad_option_syntax", deskcrop_refusal_bad_option_syntax},
            {"invalid_tolerance", deskcrop_refusal_invalid_tolerance},
            {"invalid_delta", deskcrop_refusal_invalid_delta},
            {"delta_twice_and_hash_line", deskcrop_refusal_delta_twice_and_hash_line},
            {"invalid_screen_names", deskcrop_refusal_invalid_screen_names},
            {"invalid_control_names", deskcrop_refusal_invalid_control_names},
            {"invalid_rectangles", deskcrop_refusal_invalid_rectangles},
            {"missing_and_directory_png", deskcrop_refusal_missing_and_directory_png},
            {"oversized_bad_and_wrong_frame_png", deskcrop_refusal_oversized_bad_and_wrong_frame_png},
            {"output_directory_errors", deskcrop_refusal_output_directory_errors},
            {"existing_blob_different_is_unchanged",
             deskcrop_refusal_existing_blob_different_is_unchanged})
