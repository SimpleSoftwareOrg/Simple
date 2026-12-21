#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/playbook/tests/playbook_fixture.h"

static playbook_t playbook_delta_book_one;
static playbook_t playbook_delta_book_two;
static char playbook_delta_room[2048];
static char playbook_delta_out_room[2048];

static const char playbook_delta_hash_hex[] =
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";

static const char playbook_delta_old_text[] =
    "playbook delta_site 1 1280 800\n"
    "host site.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,100,40 "
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb:3 none Send\n"
    "screen home_screen\n"
    "check home_screen crop 0,0,1280,800 "
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 5\n"
    "step 1 move send_btn home_screen 1000\n"
    "step 2 click send_btn home_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 2 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

static const size_t playbook_delta_old_len = sizeof playbook_delta_old_text - 1u;

static const uint8_t playbook_delta_old_digest[32] = {
    0xec, 0x20, 0x24, 0xfe, 0x79, 0xfe, 0x0c, 0x3c, 0xa8, 0x61, 0xac, 0x27, 0xb9, 0x6b, 0x1d, 0x80,
    0x53, 0x43, 0x42, 0xa5, 0x70, 0xe6, 0xe2, 0xf4, 0xe0, 0xb8, 0x69, 0x3a, 0x3e, 0xa2, 0x1b, 0x1a,
};

static const char playbook_delta_hash_check_with_delta[] =
    "check home_screen hash 0,0,1280,800 "
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 1";

static const char playbook_delta_model_check_with_delta[] =
    "check home_screen model 0,0,1280,800 session_alive 1";

static void playbook_delta_build_crop_book(core_buf_t *buf, const char *ref_suffix,
                                           const char *tail_suffix) {
    playbook_put_line(buf, "playbook delta_site 1 1280 800");
    playbook_put_line(buf, "host site.test.example");
    playbook_put_line(buf, "precond session_alive");
    playbook_put_line(buf, "landmark home_screen");
    core_buf_put_str(buf, core_str_from_cstr("control send_btn 10,20,100,40 "));
    core_buf_put_str(buf, core_str_from_cstr(playbook_delta_hash_hex));
    core_buf_put_str(buf, core_str_from_cstr(ref_suffix));
    core_buf_put_str(buf, core_str_from_cstr(" none Send\n"));
    playbook_put_line(buf, "screen home_screen");
    core_buf_put_str(buf, core_str_from_cstr("check home_screen crop 0,0,1280,800 "));
    core_buf_put_str(buf, core_str_from_cstr(playbook_delta_hash_hex));
    core_buf_put_str(buf, core_str_from_cstr(tail_suffix));
    core_buf_put_char(buf, '\n');
    playbook_put_min_tail(buf);
}

static playbook_rc playbook_delta_parse_crop(const char *ref_suffix, const char *tail_suffix,
                                             playbook_error_t *err) {
    core_buf_t buf;
    if (!core_buf_init(&buf, playbook_delta_room, sizeof playbook_delta_room)) {
        return PLAYBOOK_REFUSED_ARG;
    }
    playbook_delta_build_crop_book(&buf, ref_suffix, tail_suffix);
    return playbook_parse(core_buf_str(&buf), &playbook_delta_book_one, err);
}

static playbook_rc playbook_delta_parse_check_line(const char *check_line, playbook_error_t *err) {
    core_buf_t buf;
    if (!core_buf_init(&buf, playbook_delta_room, sizeof playbook_delta_room)) {
        return PLAYBOOK_REFUSED_ARG;
    }
    playbook_put_line(&buf, "playbook delta_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 10,20,100,40 none none Send");
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, check_line);
    playbook_put_min_tail(&buf);
    return playbook_parse(core_buf_str(&buf), &playbook_delta_book_one, err);
}

static void playbook_delta_test_struct_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(playbook_control_t), 144);
    CHECK_EQ_U64(test, sizeof(playbook_check_t), 46);
}

static void playbook_delta_test_delta_values(ctest_t *test) {
    static const char *const refs[3] = {
        ":3:0",
        ":3:1",
        ":3:255",
    };
    static const char *const tails[3] = {
        " 5 0",
        " 5 1",
        " 5 255",
    };
    static const uint8_t want[3] = {0, 1, 255};
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    for (uint32_t idx = 0; idx < 3; idx++) {
        CHECK_EQ_U64(test, playbook_delta_parse_crop(refs[idx], tails[idx], &err), PLAYBOOK_OK);
        CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_delta, want[idx]);
        CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[1].crop_delta, want[idx]);
        CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_tol, 3);
        CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[1].crop_tol, 5);
    }
}

static void playbook_delta_test_old_text_hash(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    uint8_t digest[32] = {0};
    core_str_t input = {playbook_delta_old_text, playbook_delta_old_len};
    CHECK_EQ_U64(test, playbook_parse(input, &playbook_delta_book_one, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_delta, 0);
    CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[1].crop_delta, 0);
    CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_tol, 3);
    CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[1].crop_tol, 5);
    CHECK(test, playbook_hash(input, digest));
    CHECK_EQ_MEM(test, digest, 32, playbook_delta_old_digest, 32);
}

static void playbook_delta_test_round_trip_without_delta(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    core_buf_t out;
    core_str_t input = {playbook_delta_old_text, playbook_delta_old_len};
    CHECK_EQ_U64(test, playbook_parse(input, &playbook_delta_book_one, &err), PLAYBOOK_OK);
    CHECK(test, core_buf_init(&out, playbook_delta_out_room, sizeof playbook_delta_out_room));
    CHECK_EQ_U64(test, playbook_write(&playbook_delta_book_one, &out), PLAYBOOK_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), playbook_delta_old_text, playbook_delta_old_len);
    CHECK_EQ_U64(test, playbook_parse(core_buf_str(&out), &playbook_delta_book_two, &err), PLAYBOOK_OK);
    CHECK(test, playbook_test_equal(&playbook_delta_book_one, &playbook_delta_book_two));
}

static void playbook_delta_test_round_trip_with_delta(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    core_buf_t out;
    core_str_t input = {playbook_delta_text, playbook_delta_len};
    CHECK_EQ_U64(test, playbook_parse(input, &playbook_delta_book_one, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_delta, 255);
    CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[1].crop_delta, 1);
    CHECK(test, core_buf_init(&out, playbook_delta_out_room, sizeof playbook_delta_out_room));
    CHECK_EQ_U64(test, playbook_write(&playbook_delta_book_one, &out), PLAYBOOK_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), playbook_delta_text, playbook_delta_len);
    CHECK_EQ_U64(test, playbook_parse(core_buf_str(&out), &playbook_delta_book_two, &err), PLAYBOOK_OK);
    CHECK(test, playbook_test_equal(&playbook_delta_book_one, &playbook_delta_book_two));
}

static void playbook_delta_test_explicit_zero(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    core_buf_t out;
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:0", " 5 0", &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_delta, 0);
    CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[1].crop_delta, 0);
    CHECK(test, core_buf_init(&out, playbook_delta_out_room, sizeof playbook_delta_out_room));
    CHECK_EQ_U64(test, playbook_write(&playbook_delta_book_one, &out), PLAYBOOK_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), playbook_delta_old_text, playbook_delta_old_len);
}

static void playbook_delta_test_refuses_256_and_non_numbers(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:256", " 5", &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 5);
    CHECK_EQ_U64(test, err.column, 98);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:999", " 5", &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:0", " 5 256", &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 7);
    CHECK_EQ_U64(test, err.column, 104);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:x", " 5", &err), PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 5);
    CHECK_EQ_U64(test, err.column, 98);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:01", " 5", &err), PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:0", " 5 x", &err), PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 7);
    CHECK_EQ_U64(test, err.column, 104);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:0", " 5 01", &err), PLAYBOOK_REFUSED_SYNTAX);
}

static void playbook_delta_test_refuses_extra_and_empty_fields(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:", " 5", &err), PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 5);
    CHECK_EQ_U64(test, err.column, 98);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:1:2", " 5", &err), PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 5);
    CHECK_EQ_U64(test, err.column, 98);
    CHECK_EQ_U64(test, playbook_delta_parse_crop(":3:0", " 5 1 2", &err), PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 7);
    CHECK_EQ_U64(test, err.column, 106);
}

static void playbook_delta_test_refuses_hash_and_model_delta(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK_EQ_U64(test, playbook_delta_parse_check_line(playbook_delta_hash_check_with_delta, &err),
                 PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 7);
    CHECK_EQ_U64(test, err.column, 102);
    CHECK_EQ_U64(test, playbook_delta_parse_check_line(playbook_delta_model_check_with_delta, &err),
                 PLAYBOOK_REFUSED_SYNTAX);
    CHECK_EQ_U64(test, err.line, 7);
    CHECK_EQ_U64(test, err.column, 52);
}

static void playbook_delta_test_non_crop_zero_delta(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK_EQ_U64(test, playbook_parse((core_str_t){playbook_minimal_text, playbook_minimal_len},
                                      &playbook_delta_book_one, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].has_crop, 0);
    CHECK_EQ_U64(test, playbook_delta_book_one.controls[0].crop_delta, 0);
    CHECK_EQ_U64(test, playbook_delta_book_one.screens[0].checks[2].crop_delta, 0);
    CHECK_EQ_U64(test, playbook_parse((core_str_t){playbook_example_text, playbook_example_len},
                                      &playbook_delta_book_two, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_delta_book_two.screens[0].checks[0].crop_delta, 0);
}

CTEST_SUITE("playbook_delta",
            {"struct_sizes_are_control_144_and_check_46", playbook_delta_test_struct_sizes},
            {"crop_check_and_control_delta_at_zero_one_255", playbook_delta_test_delta_values},
            {"old_text_without_delta_has_zero_and_pinned_hash", playbook_delta_test_old_text_hash},
            {"canonical_round_trip_without_delta", playbook_delta_test_round_trip_without_delta},
            {"canonical_round_trip_with_delta", playbook_delta_test_round_trip_with_delta},
            {"explicit_zero_delta_is_dropped_by_writer", playbook_delta_test_explicit_zero},
            {"refuses_256_and_non_number_delta", playbook_delta_test_refuses_256_and_non_numbers},
            {"refuses_extra_and_empty_delta_fields", playbook_delta_test_refuses_extra_and_empty_fields},
            {"refuses_delta_on_hash_and_model_check", playbook_delta_test_refuses_hash_and_model_delta},
            {"hash_model_and_none_control_have_zero_delta", playbook_delta_test_non_crop_zero_delta})
