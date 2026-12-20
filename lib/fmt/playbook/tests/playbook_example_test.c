#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/playbook/tests/playbook_fixture.h"

static playbook_t book_one;
static playbook_t book_two;
static char out_room[4096];
static char copy_room[512];
static char second_room[1024];

static void check_filled_hash(ctest_t *test, const uint8_t digest[32], uint8_t byte_val) {
    uint8_t expected[32];
    memset(expected, byte_val, 32);
    CHECK_EQ_MEM(test, digest, 32, expected, 32);
}

static void check_example_header(ctest_t *test, const playbook_t *book) {
    CHECK_EQ_STR(test, book->name, "local_form_create");
    CHECK_EQ_U64(test, book->name_len, 17);
    CHECK_EQ_U64(test, book->format_ver, 1);
    CHECK_EQ_U64(test, book->frame_width, 1280);
    CHECK_EQ_U64(test, book->frame_height, 800);
    CHECK_EQ_U64(test, book->host_count, 1);
    CHECK_EQ_STR(test, book->hosts[0].name, "form.test.example");
    CHECK_EQ_U64(test, book->hosts[0].len, 17);
    CHECK_EQ_U64(test, book->precond_count, 4);
    CHECK_EQ_U64(test, book->preconds[0], PLAYBOOK_PRECOND_SESSION_ALIVE);
    CHECK_EQ_U64(test, book->preconds[1], PLAYBOOK_PRECOND_CONSOLE_UNLOCKED);
    CHECK_EQ_U64(test, book->preconds[2], PLAYBOOK_PRECOND_MEDIA_STAGED);
    CHECK_EQ_U64(test, book->preconds[3], PLAYBOOK_PRECOND_HOST_ALLOWED);
    CHECK_EQ_U64(test, book->landmark_screen, 0);
    CHECK_EQ_U64(test, book->total_wait_ms, 86000);
}

static void check_example_controls(ctest_t *test, const playbook_t *book) {
    CHECK_EQ_U64(test, book->control_count, 6);
    CHECK_EQ_STR(test, book->controls[0].name, "title_input");
    CHECK_EQ_U64(test, book->controls[0].region.pos_x, 240);
    CHECK_EQ_U64(test, book->controls[0].region.pos_y, 180);
    CHECK_EQ_U64(test, book->controls[0].region.width, 640);
    CHECK_EQ_U64(test, book->controls[0].region.height, 40);
    CHECK_EQ_U64(test, book->controls[0].has_crop, 1);
    CHECK_EQ_U64(test, book->controls[0].crop_tol, 3);
    check_filled_hash(test, book->controls[0].crop_hash, 0x11);
    CHECK_EQ_U64(test, book->controls[0].fallback_qid, PLAYBOOK_QID_LOCATE_CONTROL);
    CHECK_EQ_STR(test, book->controls[0].label, "Title");
    CHECK_EQ_STR(test, book->controls[3].name, "upload_btn");
    CHECK_EQ_STR(test, book->controls[3].label, "Add image");
    CHECK_EQ_U64(test, book->controls[3].label_len, 9);
    check_filled_hash(test, book->controls[5].crop_hash, 0x66);
    CHECK_EQ_STR(test, book->controls[5].name, "submit_btn");
    CHECK_EQ_STR(test, book->controls[5].label, "Publish");
}

static void check_example_screens(ctest_t *test, const playbook_t *book) {
    CHECK_EQ_U64(test, book->screen_count, 11);
    CHECK_EQ_STR(test, book->screens[0].name, "signed_in_home");
    CHECK_EQ_U64(test, book->screens[0].check_count, 2);
    CHECK_EQ_U64(test, book->screens[0].checks[0].present, 1);
    check_filled_hash(test, book->screens[0].checks[0].hash, 0x77);
    CHECK_EQ_U64(test, book->screens[0].checks[2].present, 1);
    CHECK_EQ_U64(test, book->screens[0].checks[2].qid, PLAYBOOK_QID_SESSION_ALIVE);
    CHECK_EQ_STR(test, book->screens[8].name, "image_attached");
    CHECK_EQ_U64(test, book->screens[8].checks[1].present, 1);
    CHECK_EQ_U64(test, book->screens[8].checks[1].crop_tol, 5);
    check_filled_hash(test, book->screens[8].checks[1].hash, 0x88);
    CHECK_EQ_STR(test, book->screens[9].name, "preview_shown");
    CHECK_EQ_U64(test, book->screens[9].checks[1].crop_tol, 4);
    check_filled_hash(test, book->screens[9].checks[1].hash, 0x99);
    CHECK_EQ_STR(test, book->screens[10].name, "post_published");
    check_filled_hash(test, book->screens[10].checks[0].hash, 0xaa);
}

static void check_example_tail(ctest_t *test, const playbook_t *book) {
    CHECK_EQ_U64(test, book->step_count, 17);
    CHECK_EQ_U64(test, book->steps[0].seq, 1);
    CHECK_EQ_U64(test, book->steps[0].kind, PLAYBOOK_STEP_MOVE);
    CHECK_EQ_U64(test, book->steps[0].arg_index, 0);
    CHECK_EQ_U64(test, book->steps[0].wait_ms, 2000);
    CHECK_EQ_U64(test, book->steps[11].kind, PLAYBOOK_STEP_UPLOAD);
    CHECK_EQ_U64(test, book->steps[11].arg_index, PLAYBOOK_MEDIA_IMAGE_1);
    CHECK_EQ_U64(test, book->steps[12].kind, PLAYBOOK_STEP_KEY);
    CHECK_EQ_U64(test, book->steps[12].arg_index, PLAYBOOK_KEY_ENTER);
    CHECK_EQ_U64(test, book->steps[16].seq, 17);
    CHECK_EQ_U64(test, book->steps[16].kind, PLAYBOOK_STEP_CLICK);
    CHECK_EQ_U64(test, book->steps[16].arg_index, 5);
    CHECK_EQ_U64(test, book->steps[16].screen_index, 10);
    CHECK_EQ_U64(test, book->steps[16].wait_ms, 10000);
    CHECK_EQ_U64(test, book->preview.region.pos_x, 160);
    CHECK_EQ_U64(test, book->preview.region.width, 960);
    CHECK_EQ_U64(test, book->preview.qid, PLAYBOOK_QID_PREVIEW_MATCHES);
    CHECK_EQ_U64(test, book->preview.field_count, 4);
    CHECK_EQ_U64(test, book->gate.step_seq, 17);
    CHECK_EQ_U64(test, book->gate.control_index, 5);
    CHECK_EQ_U64(test, book->gate.qid, PLAYBOOK_QID_SUBMIT_READY);
    CHECK_EQ_U64(test, book->readback_count, 1);
    CHECK_EQ_U64(test, book->readbacks[0].screen_index, 10);
    CHECK_EQ_U64(test, book->readbacks[0].qid, PLAYBOOK_QID_READBACK_OUTCOME);
    CHECK_EQ_U64(test, book->readbacks[0].wait_ms, 15000);
}

static void test_example_parses_every_field(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_REFUSED_SYNTAX, 99, 99};
    core_str_t input = {playbook_example_text, playbook_example_len};
    CHECK_EQ_U64(test, playbook_parse(input, &book_one, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, err.reason, PLAYBOOK_OK);
    CHECK_EQ_U64(test, err.line, 0);
    CHECK_EQ_U64(test, err.column, 0);
    check_example_header(test, &book_one);
    check_example_controls(test, &book_one);
    check_example_screens(test, &book_one);
    check_example_tail(test, &book_one);
}

static void test_example_hash_pinned_literal(ctest_t *test) {
    static const uint8_t expected[32] = {
        0x22, 0x17, 0xf1, 0x82, 0x22, 0xe3, 0x56, 0xe0, 0x03, 0xff, 0xe8, 0x2b, 0x5f, 0x26, 0x5d, 0xbe,
        0xb9, 0x73, 0x52, 0xbc, 0xad, 0x84, 0xbb, 0x17, 0x7d, 0x1d, 0x7e, 0xbf, 0x06, 0xd0, 0xd9, 0x0b,
    };
    uint8_t digest[32] = {0};
    core_str_t input = {playbook_example_text, playbook_example_len};
    CHECK_EQ_U64(test, playbook_example_len, 3065);
    CHECK(test, playbook_hash(input, digest));
    CHECK_EQ_MEM(test, digest, 32, expected, 32);
    CHECK(test, !playbook_hash(input, NULL));
    CHECK(test, !playbook_hash((core_str_t){NULL, 1}, digest));
    CHECK(test, playbook_hash((core_str_t){NULL, 0}, digest));
}

static void test_example_roundtrip_bytes_and_struct(ctest_t *test) {
    core_str_t input = {playbook_example_text, playbook_example_len};
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK_EQ_U64(test, playbook_parse(input, &book_one, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_write(&book_one, &out), PLAYBOOK_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), playbook_example_text, playbook_example_len);
    CHECK_EQ_U64(test, playbook_parse(core_buf_str(&out), &book_two, &err), PLAYBOOK_OK);
    CHECK(test, playbook_test_equal(&book_one, &book_two));
}

static void test_input_buffer_can_be_dropped(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    core_buf_t out;
    memcpy(copy_room, playbook_minimal_text, playbook_minimal_len);
    CHECK_EQ_U64(test, playbook_parse((core_str_t){copy_room, playbook_minimal_len}, &book_one, &err), PLAYBOOK_OK);
    memset(copy_room, 'X', playbook_minimal_len);
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK_EQ_U64(test, playbook_write(&book_one, &out), PLAYBOOK_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), playbook_minimal_text, playbook_minimal_len);
}

static void test_noncanonical_checks_canonicalize_on_write(ctest_t *test) {
    core_buf_t src;
    core_buf_t out;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&src, out_room, sizeof out_room));
    playbook_put_line(&src, "playbook canon_test 1 1280 800");
    playbook_put_line(&src, "host site.test.example");
    playbook_put_line(&src, "precond session_alive");
    playbook_put_line(&src, "landmark home_screen");
    playbook_put_line(&src, "control send_btn 10,20,100,40 none none Send");
    playbook_put_line(&src, "screen home_screen");
    playbook_put_line(&src, "check home_screen model 0,0,1280,800 session_alive");
    playbook_put_line(&src, "check home_screen hash 0,0,1280,64 "
                            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    playbook_put_min_tail(&src);
    CHECK_EQ_U64(test, playbook_parse(core_buf_str(&src), &book_one, &err), PLAYBOOK_OK);
    CHECK(test, core_buf_init(&out, second_room, sizeof second_room));
    CHECK_EQ_U64(test, playbook_write(&book_one, &out), PLAYBOOK_OK);
    CHECK_EQ_U64(test, playbook_parse(core_buf_str(&out), &book_two, &err), PLAYBOOK_OK);
    CHECK(test, playbook_test_equal(&book_one, &book_two));
}

CTEST_SUITE("playbook_example",
            {"example_parses_every_field", test_example_parses_every_field},
            {"example_hash_pinned_literal", test_example_hash_pinned_literal},
            {"example_roundtrip_bytes_and_struct", test_example_roundtrip_bytes_and_struct},
            {"input_buffer_can_be_dropped", test_input_buffer_can_be_dropped},
            {"noncanonical_checks_canonicalize_on_write", test_noncanonical_checks_canonicalize_on_write})
