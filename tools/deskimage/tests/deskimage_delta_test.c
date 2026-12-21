#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/deskimage.h"
#include "tools/deskimage/tests/deskimage_assert.h"
#include "tools/deskimage/tests/deskimage_kit.h"

typedef struct deskimage_delta_edit {
    const char *needle;
    const char *replacement;
} deskimage_delta_edit;

typedef struct deskimage_delta_case {
    const char *suffix;
    const char *message;
} deskimage_delta_case;

static char deskimage_delta_control[192];
static char deskimage_delta_check[192];
static char deskimage_delta_suffix[16];

static bool deskimage_delta_edit_apply(const char *source, const deskimage_delta_edit *edit, char *out,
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

static bool deskimage_delta_build(deskimage_test_state *state, const char *control_line,
                                  const char *check_line) {
    static const char *const hosts[] = {"site-a.example"};
    static const char control_needle[] =
        "control submit_btn 900,640,160,44 "
        "1111111111111111111111111111111111111111111111111111111111111111:3 locate_control Post";
    static const char check_needle[] =
        "check post_published hash 0,0,1280,64 "
        "2222222222222222222222222222222222222222222222222222222222222222";
    if (!deskimage_test_make_playbook(state->base_playbook, 4096u, hosts, 1u)) {
        return false;
    }
    deskimage_delta_edit control_edit = {control_needle, control_line};
    deskimage_delta_edit check_edit = {check_needle, check_line};
    if (!deskimage_delta_edit_apply(state->base_playbook, &control_edit, state->scratch_b,
                                    DESKIMAGE_TEST_SCRATCH_BYTES)) {
        return false;
    }
    return deskimage_delta_edit_apply(state->scratch_b, &check_edit, state->scratch_a,
                                      DESKIMAGE_TEST_SCRATCH_BYTES);
}

static bool deskimage_delta_control_line(char *out, size_t capacity, const char *suffix) {
    int32_t written = snprintf(out, capacity,
                               "control submit_btn 900,640,160,44 "
                               "1111111111111111111111111111111111111111111111111111111111111111:3%s "
                               "locate_control Post",
                               suffix);
    return written > 0 && (size_t)written < capacity;
}

static bool deskimage_delta_check_crop_line(char *out, size_t capacity, const char *suffix) {
    int32_t written = snprintf(out, capacity,
                               "check post_published crop 0,0,1280,64 "
                               "2222222222222222222222222222222222222222222222222222222222222222 %s",
                               suffix);
    return written > 0 && (size_t)written < capacity;
}

static bool deskimage_delta_check_record(char *out, size_t capacity, const char *record) {
    int32_t written = snprintf(out, capacity, "check post_published %s", record);
    return written > 0 && (size_t)written < capacity;
}

static int32_t deskimage_delta_run(deskimage_test_state *state) {
    if (!deskimage_test_write_bytes(2u, "delta.playbook", state->scratch_a, strlen(state->scratch_a))) {
        return -1;
    }
    char *path = deskimage_test_path(state, 2u, "delta.playbook");
    if (path == NULL) {
        return -1;
    }
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    return (int32_t)deskimage_test_cli(4, arguments);
}

static void deskimage_delta_expect_refused(ctest_t *test, deskimage_test_state *state, uint32_t line,
                                           const char *message) {
    CHECK_EQ_I64(test, deskimage_delta_run(state), 2);
    CHECK_EQ_STR(test, state->out_sink.data, "");
    char *path = deskimage_test_path(state, 2u, "delta.playbook");
    CHECK(test, path != NULL && deskimage_assert_contains(state->err_sink.data, path));
    char location[64];
    int32_t written = snprintf(location, sizeof location, ":%u: ", line);
    CHECK(test, written > 0 && (size_t)written < sizeof location);
    CHECK(test, deskimage_assert_contains(state->err_sink.data, location));
    CHECK(test, deskimage_assert_contains(state->err_sink.data, message));
    CHECK(test, strncmp(state->err_sink.data, "deskimage: error: ", 18u) == 0);
}

static void deskimage_delta_t_check_crop_accepts_delta_0_1_255(ctest_t *test) {
    static const char *const deltas[3] = {"0", "1", "255"};
    deskimage_test_state *state = deskimage_test_state_get();
    for (uint32_t index = 0; index < 3u; index++) {
        int32_t written = snprintf(deskimage_delta_suffix, sizeof deskimage_delta_suffix, "5 %s",
                                   deltas[index]);
        CHECK(test, written > 0 && (size_t)written < sizeof deskimage_delta_suffix);
        CHECK(test, deskimage_delta_control_line(deskimage_delta_control,
                                                 sizeof deskimage_delta_control, ""));
        CHECK(test, deskimage_delta_check_crop_line(deskimage_delta_check,
                                                    sizeof deskimage_delta_check, deskimage_delta_suffix));
        CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
        CHECK_EQ_I64(test, deskimage_delta_run(state), 0);
        CHECK_EQ_STR(test, state->err_sink.data, "");
    }
}

static void deskimage_delta_t_control_crop_accepts_delta_0_1_255(ctest_t *test) {
    static const char *const deltas[3] = {"0", "1", "255"};
    deskimage_test_state *state = deskimage_test_state_get();
    for (uint32_t index = 0; index < 3u; index++) {
        int32_t written = snprintf(deskimage_delta_suffix, sizeof deskimage_delta_suffix, ":%s",
                                   deltas[index]);
        CHECK(test, written > 0 && (size_t)written < sizeof deskimage_delta_suffix);
        CHECK(test, deskimage_delta_control_line(deskimage_delta_control,
                                                 sizeof deskimage_delta_control, deskimage_delta_suffix));
        CHECK(test, deskimage_delta_check_crop_line(deskimage_delta_check,
                                                    sizeof deskimage_delta_check, "5"));
        CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
        CHECK_EQ_I64(test, deskimage_delta_run(state), 0);
        CHECK_EQ_STR(test, state->err_sink.data, "");
    }
}

static void deskimage_delta_t_check_crop_delta_faults_are_refused(ctest_t *test) {
    static const deskimage_delta_case cases[] = {
        {"5 256", "crop delta out of range: 256"},
        {"5 999", "crop delta out of range: 999"},
        {"5 x", "invalid crop delta: 'x'"},
        {"5 01", "invalid crop delta: '01'"},
        {"5 7 extra", "invalid crop check record"},
        {"5 ", "invalid crop delta: ''"}
    };
    deskimage_test_state *state = deskimage_test_state_get();
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, deskimage_delta_control_line(deskimage_delta_control,
                                                 sizeof deskimage_delta_control, ""));
        CHECK(test, deskimage_delta_check_crop_line(deskimage_delta_check,
                                                    sizeof deskimage_delta_check, cases[index].suffix));
        CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
        deskimage_delta_expect_refused(test, state, 10u, cases[index].message);
    }
}

static void deskimage_delta_t_hash_and_model_check_delta_are_refused(ctest_t *test) {
    static const deskimage_delta_case cases[] = {
        {"hash 0,0,1280,64 "
         "2222222222222222222222222222222222222222222222222222222222222222 0",
         "invalid hash check record"},
        {"model 0,0,1280,64 screen_matches 0", "invalid model check record"}
    };
    deskimage_test_state *state = deskimage_test_state_get();
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, deskimage_delta_control_line(deskimage_delta_control,
                                                 sizeof deskimage_delta_control, ""));
        CHECK(test, deskimage_delta_check_record(deskimage_delta_check,
                                                 sizeof deskimage_delta_check, cases[index].suffix));
        CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
        deskimage_delta_expect_refused(test, state, 10u, cases[index].message);
    }
}

static void deskimage_delta_t_control_crop_ref_delta_faults_are_refused(ctest_t *test) {
    static const deskimage_delta_case cases[] = {
        {":256", "invalid crop_ref: '1111111111111111111111111111111111111111111111111111111111111111:3:256'"},
        {":999", "invalid crop_ref: '1111111111111111111111111111111111111111111111111111111111111111:3:999'"},
        {":x", "invalid crop_ref: '1111111111111111111111111111111111111111111111111111111111111111:3:x'"},
        {":", "invalid crop_ref: '1111111111111111111111111111111111111111111111111111111111111111:3:'"},
        {":5:x", "invalid crop_ref: '1111111111111111111111111111111111111111111111111111111111111111:3:5:x'"},
        {":01", "invalid crop_ref: '1111111111111111111111111111111111111111111111111111111111111111:3:01'"}
    };
    deskimage_test_state *state = deskimage_test_state_get();
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, deskimage_delta_control_line(deskimage_delta_control,
                                                 sizeof deskimage_delta_control, cases[index].suffix));
        CHECK(test, deskimage_delta_check_crop_line(deskimage_delta_check,
                                                    sizeof deskimage_delta_check, "5"));
        CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
        deskimage_delta_expect_refused(test, state, 6u, cases[index].message);
    }
}

static void deskimage_delta_t_output_is_byte_identical_without_deltas(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    CHECK(test, deskimage_delta_control_line(deskimage_delta_control, sizeof deskimage_delta_control, ""));
    CHECK(test, deskimage_delta_check_crop_line(deskimage_delta_check, sizeof deskimage_delta_check, "5"));
    CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
    CHECK_EQ_I64(test, deskimage_delta_run(state), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    size_t first_length = state->out_sink.length;
    CHECK(test, first_length > 0u && first_length < DESKIMAGE_TEST_OUT_BYTES);
    memcpy(state->lower, state->out_sink.data, first_length);
    state->lower[first_length] = '\0';
    CHECK(test, deskimage_delta_control_line(deskimage_delta_control, sizeof deskimage_delta_control, ":255"));
    CHECK(test, deskimage_delta_check_crop_line(deskimage_delta_check, sizeof deskimage_delta_check,
                                                "5 255"));
    CHECK(test, deskimage_delta_build(state, deskimage_delta_control, deskimage_delta_check));
    CHECK_EQ_I64(test, deskimage_delta_run(state), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_MEM(test, state->out_sink.data, state->out_sink.length, state->lower, first_length);
}

CTEST_SUITE("deskimage_delta",
            {"test_crop_check_accepts_delta_0_1_255",
             deskimage_delta_t_check_crop_accepts_delta_0_1_255},
            {"test_control_crop_accepts_delta_0_1_255",
             deskimage_delta_t_control_crop_accepts_delta_0_1_255},
            {"test_check_crop_delta_faults_are_refused",
             deskimage_delta_t_check_crop_delta_faults_are_refused},
            {"test_hash_and_model_check_delta_are_refused",
             deskimage_delta_t_hash_and_model_check_delta_are_refused},
            {"test_control_crop_ref_delta_faults_are_refused",
             deskimage_delta_t_control_crop_ref_delta_faults_are_refused},
            {"test_output_is_byte_identical_without_deltas",
             deskimage_delta_t_output_is_byte_identical_without_deltas})
