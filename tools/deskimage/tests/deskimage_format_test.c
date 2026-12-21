#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/deskimage.h"
#include "tools/deskimage/tests/deskimage_assert.h"
#include "tools/deskimage/tests/deskimage_kit.h"

typedef struct deskimage_format_edit {
    const char *needle;
    const char *replacement;
} deskimage_format_edit;

static bool deskimage_format_edit_apply(const char *source, const deskimage_format_edit *edit, char *out,
                                        size_t capacity) {
    const char *found = strstr(source, edit->needle);
    if (found == NULL) {
        return false;
    }
    core_buf_t buffer;
    (void)core_buf_init(&buffer, out, capacity);
    core_buf_put(&buffer, source, (size_t)(found - source));
    core_buf_put_str(&buffer, core_str_from_cstr(edit->replacement));
    core_buf_put_str(&buffer, core_str_from_cstr(found + strlen(edit->needle)));
    return !core_buf_overflow(&buffer);
}

static void deskimage_format_expect_bad(ctest_t *test, const void *bytes, size_t size) {
    deskimage_test_state *state = deskimage_test_state_get();
    deskimage_test_reset();
    CHECK(test, deskimage_test_write_bytes(2u, "bad.playbook", bytes, size));
    char *path = deskimage_test_path(state, 2u, "bad.playbook");
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(4, arguments), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    CHECK(test, deskimage_assert_contains(state->err_sink.data, path));
}

static void deskimage_format_expect_edit(ctest_t *test, const char *source, const deskimage_format_edit *edit) {
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_format_edit_apply(source, edit, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_format_expect_bad(test, state->scratch_b, strlen(state->scratch_b));
}

static void deskimage_format_bad_records(ctest_t *test, const char *base) {
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){"gate 2 submit_btn", "gate 1 submit_btn"});
    deskimage_format_expect_edit(test, base,
                                 &(deskimage_format_edit){"check signed_in_home model",
                                                          "check post_published model"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){"locate_control Post",
                                                                      "locate_control  Post"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){"locate_control Post",
                                                                      "locate_control Post "});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "screen post_published\n",
        "screen post_published\ncheck post_published hash 0,0,1280,64 "
        "1111111111111111111111111111111111111111111111111111111111111111\n"});
}

static void deskimage_format_bad_missing_records(ctest_t *test, const char *base) {
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "readback post_published readback_outcome 15000\n", ""});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){"gate 2 submit_btn submit_ready\n", ""});
}

static void deskimage_format_bad_headers(ctest_t *test, const char *base) {
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "host site-a.example\n", "host site-a.example\n\n"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "playbook sample_pb", "# comment\nplaybook sample_pb"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "playbook sample_pb 1 1280 800\n", "playbook sample_pb 1 1280 800\r\n"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "host site-a.example", "host\tsite-a.example"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "host site-a.example", "host  site-a.example"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "host site-a.example", "host site-a.example "});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "host site-a.example", "host"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "playbook sample_pb 1 1280 800", "playbook sample_pb 2 1280 800"});
    deskimage_format_expect_edit(test, base, &(deskimage_format_edit){
        "playbook sample_pb 1 1280 800", "playbook sample_pb 1 1024 768"});
}

static void deskimage_format_bad_too_large(ctest_t *test, const char *base) {
    deskimage_test_state *state = deskimage_test_state_get();
    core_buf_t buffer;
    (void)core_buf_init(&buffer, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES);
    core_buf_put_str(&buffer, core_str_from_cstr(base));
    for (uint32_t index = 0; index < 800u; index++) {
        core_buf_put_str(&buffer, core_str_from_cstr("readback post_published readback_outcome 15000\n"));
    }
    CHECK(test, !core_buf_overflow(&buffer));
    deskimage_format_expect_bad(test, state->scratch_b, core_buf_len(&buffer));
}

static void deskimage_format_bad_long_line(ctest_t *test, const char *base) {
    deskimage_test_state *state = deskimage_test_state_get();
    const char *found = strstr(base, "locate_control Post");
    CHECK(test, found != NULL);
    if (found == NULL) {
        return;
    }
    core_buf_t buffer;
    (void)core_buf_init(&buffer, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES);
    core_buf_put(&buffer, base, (size_t)(found - base));
    core_buf_put_str(&buffer, core_str_from_cstr("locate_control "));
    for (uint32_t index = 0; index < 70u; index++) {
        core_buf_put_char(&buffer, 'x');
    }
    core_buf_put_str(&buffer, core_str_from_cstr(found + strlen("locate_control Post")));
    CHECK(test, !core_buf_overflow(&buffer));
    deskimage_format_expect_bad(test, state->scratch_b, core_buf_len(&buffer));
}

static void deskimage_format_bad_raw(ctest_t *test, const char *base, size_t base_length) {
    const char *invalid_utf8 = "playbook bad 1 1280 800\nhost \xff.example\n";
    const char *after_header = strchr(base, '\n');
    deskimage_format_expect_bad(test, "", 0);
    deskimage_format_expect_bad(test, base, base_length - 1u);
    deskimage_format_expect_bad(test, invalid_utf8, strlen(invalid_utf8));
    CHECK(test, after_header != NULL);
    if (after_header != NULL) {
        deskimage_format_expect_bad(test, after_header + 1u, strlen(after_header + 1u));
    }
}

static void test_non_playbook_files_and_format_violations_are_refused(ctest_t *test) {
    static const char *const hosts[] = {"site-a.example"};
    deskimage_test_state *state = deskimage_test_state_get();
    char *base = state->base_playbook;
    deskimage_test_reset();
    CHECK(test, deskimage_test_make_playbook(base, 4096u, hosts, 1u));
    size_t base_length = strlen(base);
    deskimage_format_bad_raw(test, base, base_length);
    deskimage_format_bad_headers(test, base);
    deskimage_format_bad_records(test, base);
    deskimage_format_bad_missing_records(test, base);
    deskimage_format_bad_too_large(test, base);
    deskimage_format_bad_long_line(test, base);
}

CTEST_SUITE("deskimage_format",
            {"test_non_playbook_files_and_format_violations_are_refused",
             test_non_playbook_files_and_format_violations_are_refused})
