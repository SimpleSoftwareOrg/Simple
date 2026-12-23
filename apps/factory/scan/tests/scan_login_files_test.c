#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/scan/scan.h"
#include "apps/factory/scan/scan_files.h"
#include "apps/factory/scan/scan_login.h"
#include "ctest/ctest.h"

extern char *mkdtemp(char *template_name);

enum {
    TEST_DIR_CAP = 64,
    TEST_PATH_CAP = 128,
    TEST_BUF_CAP = 70000,
    TEST_FORM_CAP = 512,
    TEST_WORDS_CAP = 8,
    TEST_FILE_EXACT = 65536,
    TEST_FILE_OVER = 65537,
    TEST_DEPTH_OK = 16,
    TEST_DEPTH_BAD = 17
};

static char test_flag[] = "--agy-login";
static char test_prog[] = "factory-scan";
static const char test_acc[] = "fake-access-tok-0123456789ABCDEF";
static const char test_ref[] = "fake-refresh-tk-fedcba9876543210";
static const char test_id_head[] = "eyJhbGciOiJub25lIn0";
static const char test_id_tail[] = "fake-id-payload-0123456789.fake-sig-987654";
static const char test_id_full[] = "eyJhbGciOiJub25lIn0.fake-id-payload-0123456789.fake-sig-987654";
static const char test_cam_acc[] = "fake-camel-acc-0123456789abcdef";
static const char test_cam_ref[] = "fake-camel-ref-fedcba9876543210";
static const char test_cam_id_head[] = "eyJ0eXAiOiJKV1QifQ";
static const char test_cam_id_tail[] = "fake-camel-id-0123456789.sig";
static const char test_cam_id_full[] = "eyJ0eXAiOiJKV1QifQ.fake-camel-id-0123456789.sig";
static const char test_client[] = "fake-client-number-98765432101234567890";
static const char test_addr[] = "https://issuer.example.invalid/oauth2/token";
static const char test_ya_short[] = "ya29.AbCdEfGhIjKlMnO";
static const char test_ya_hit[] = "ya29.AbCdEfGhIjKlMnO.";
static const char test_ya_wrap[] = "diff --git a/x b/x\n+ya29.AbCdEf\n+GhIjKlMnOp\n";
static const char test_ya_esc[] = "{\"note\":\"ya\\u00329.AbCd\\u0045fGhIjKlMnOp\"}";
static const char test_rf_short[] = "1//0AbCdEfGhIjKlMnOpQrStU-_";
static const char test_rf_hit[] = "1//0AbCdEfGhIjKlMnOpQrStU-_x";
static const char test_rf_wrap[] = "diff --git a/x b/x\n+1//0AbCdEfGh\n+IjKlMnOpQrStUvWx\n";
static const char test_rf_esc[] = "{\"note\":\"1\\/\\/0AbCdEfGh\\u0049jKlMnOpQrStUvWx\"}";

static const char test_login_json[] =
    "{\"client_id\":\"fake-client-number-98765432101234567890\","
    "\"issuer\":\"https://issuer.example.invalid/oauth2/token\","
    "\"access_token\":\"fake-access-tok-0123456789ABCDEF\","
    "\"refresh_token\":\"fake-refresh-tk-fedcba9876543210\","
    "\"id_token\":\"eyJhbGciOiJub25lIn0.fake-id-payload-0123456789.fake-sig-987654\","
    "\"nested\":{\"accessToken\":\"fake-camel-acc-0123456789abcdef\","
    "\"refreshToken\":\"fake-camel-ref-fedcba9876543210\","
    "\"idToken\":\"eyJ0eXAiOiJKV1QifQ.fake-camel-id-0123456789.sig\"}}";

static char test_dir[TEST_DIR_CAP];
static char test_sub[TEST_PATH_CAP];
static char test_login[TEST_PATH_CAP];
static char test_patch[TEST_PATH_CAP];
static char test_report[TEST_PATH_CAP];
static char test_third[TEST_PATH_CAP];
static char test_bad_file[TEST_PATH_CAP];
static char test_out_path[TEST_PATH_CAP];
static char test_err_path[TEST_PATH_CAP];
static char test_missing[TEST_PATH_CAP];
static char test_buf[TEST_BUF_CAP];
static char test_form[TEST_FORM_CAP];
static char test_body[TEST_FORM_CAP * 2];

static void test_path_set(char *out, const char *name) {
    (void)snprintf(out, TEST_PATH_CAP, "%s/%s", test_dir, name);
}

static bool test_write_file(const char *path, const char *bytes, size_t len) {
    FILE *file = fopen(path, "wb");
    bool written;
    if (file == NULL) return false;
    written = fwrite(bytes, 1, len, file) == len;
    return fclose(file) == 0 && written;
}

static bool test_setup(void) {
    (void)snprintf(test_dir, sizeof test_dir, "%s", "/tmp/scan-agy-XXXXXX");
    if (mkdtemp(test_dir) == NULL) return false;
    test_path_set(test_sub, "folder");
    test_path_set(test_login, "login.json");
    test_path_set(test_patch, "patch.diff");
    test_path_set(test_report, "report.json");
    test_path_set(test_third, "third.diff");
    test_path_set(test_bad_file, "bad.json");
    test_path_set(test_out_path, "stdout.txt");
    test_path_set(test_err_path, "stderr.txt");
    test_path_set(test_missing, "none.json");
    if (mkdir(test_sub, 0700) != 0) return false;
    if (!test_write_file(test_login, test_login_json, sizeof test_login_json - 1u)) return false;
    if (!test_write_file(test_patch, "diff --git a/a b/a\n+clean\n", 26u)) return false;
    if (!test_write_file(test_report, "{\"title\":\"clean\"}", 17u)) return false;
    return test_write_file(test_third, "diff --git a/b b/b\n+clean\n", 26u);
}

static void test_cleanup(void) {
    (void)unlink(test_login);
    (void)unlink(test_patch);
    (void)unlink(test_report);
    (void)unlink(test_third);
    (void)unlink(test_bad_file);
    (void)unlink(test_out_path);
    (void)unlink(test_err_path);
    (void)rmdir(test_sub);
    (void)rmdir(test_dir);
}

static bool test_file_empty(const char *path) {
    struct stat info;
    return stat(path, &info) == 0 && info.st_size == 0;
}

static uint8_t test_run_quiet(int32_t count, char *const *words, bool *silent) {
    int saved_out = dup(STDOUT_FILENO);
    int saved_err = dup(STDERR_FILENO);
    int out_fd = open(test_out_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    int err_fd = open(test_err_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    uint8_t code;
    if (saved_out < 0 || saved_err < 0 || out_fd < 0 || err_fd < 0) return UINT8_MAX;
    (void)dup2(out_fd, STDOUT_FILENO);
    (void)dup2(err_fd, STDERR_FILENO);
    code = scan_files(count, words);
    (void)fflush(stdout);
    (void)fflush(stderr);
    (void)dup2(saved_out, STDOUT_FILENO);
    (void)dup2(saved_err, STDERR_FILENO);
    (void)close(saved_out);
    (void)close(saved_err);
    (void)close(out_fd);
    (void)close(err_fd);
    *silent = test_file_empty(test_out_path) && test_file_empty(test_err_path);
    return code;
}

static uint8_t test_scan_with(char *login, char *patch, char *report, char *third) {
    char *words[TEST_WORDS_CAP] = {test_prog, test_flag, login, patch, report, third};
    bool silent = false;
    uint8_t code = test_run_quiet(third == NULL ? 5 : 6, words, &silent);
    return silent ? code : UINT8_MAX;
}

static uint8_t test_check_only(char *login) {
    char *words[TEST_WORDS_CAP] = {test_prog, test_flag, login};
    bool silent = false;
    uint8_t code = test_run_quiet(3, words, &silent);
    return silent ? code : UINT8_MAX;
}

static size_t test_encode_rev(const char *src, char *dst) {
    size_t len = strlen(src);
    for (size_t idx = 0; idx < len; idx++) dst[idx] = src[len - 1u - idx];
    dst[len] = '\0';
    return len;
}

static size_t test_encode_hex(const char *src, char *dst) {
    static const char hex[] = "0123456789abcdef";
    size_t len = strlen(src);
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = (unsigned char)src[idx];
        dst[idx * 2u] = hex[byte >> 4u];
        dst[idx * 2u + 1u] = hex[byte & 15u];
    }
    dst[len * 2u] = '\0';
    return len * 2u;
}

static size_t test_encode_b64(const char *src, char *dst) {
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t len = strlen(src);
    size_t out = 0;
    for (size_t idx = 0; idx < len; idx += 3u) {
        uint32_t triple = (uint32_t)(unsigned char)src[idx] << 16u;
        if (idx + 1u < len) triple |= (uint32_t)(unsigned char)src[idx + 1u] << 8u;
        if (idx + 2u < len) triple |= (uint32_t)(unsigned char)src[idx + 2u];
        dst[out++] = b64[(triple >> 18u) & 63u];
        dst[out++] = b64[(triple >> 12u) & 63u];
        dst[out++] = idx + 1u < len ? b64[(triple >> 6u) & 63u] : '=';
        dst[out++] = idx + 2u < len ? b64[triple & 63u] : '=';
    }
    dst[out] = '\0';
    return out;
}

static size_t test_make_form(uint32_t form, const char *src, char *dst) {
    size_t len = strlen(src);
    if (form == 0u) {
        memcpy(dst, src, len + 1u);
        return len;
    }
    if (form == 1u) return test_encode_rev(src, dst);
    if (form == 2u) return test_encode_hex(src, dst);
    return test_encode_b64(src, dst);
}

static bool test_place_hit(const char *token, uint32_t form, uint32_t where) {
    size_t form_len = test_make_form(form, token, test_form);
    size_t body_len;
    if (!test_write_file(test_patch, "diff --git a/a b/a\n+clean\n", 26u)) return false;
    if (!test_write_file(test_report, "{\"title\":\"clean\"}", 17u)) return false;
    if (!test_write_file(test_third, "diff --git a/b b/b\n+clean\n", 26u)) return false;
    if (where == 1u) {
        body_len = (size_t)snprintf(test_body, sizeof test_body, "{\"note\":\"%.*s\"}", (int)form_len, test_form);
        if (!test_write_file(test_report, test_body, body_len)) return false;
    } else {
        body_len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%.*s\n", (int)form_len, test_form);
        if (!test_write_file(where == 0u ? test_patch : test_third, test_body, body_len)) return false;
    }
    return test_scan_with(test_login, test_patch, test_report, test_third) == SCAN_FOUND;
}

static void t_login_all_tokens_all_forms_all_files(ctest_t *test) {
    static const char *const tokens[] = {test_acc, test_ref, test_id_tail, test_cam_acc, test_cam_ref, test_cam_id_tail};
    CHECK(test, test_setup());
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, test_third), SCAN_CLEAN);
    for (size_t idx = 0; idx < sizeof tokens / sizeof tokens[0]; idx++) {
        for (uint32_t form = 0; form < 4u; form++) {
            for (uint32_t where = 0; where < 3u; where++) {
                CHECK(test, test_place_hit(tokens[idx], form, where));
            }
        }
    }
    test_cleanup();
}

static void t_login_stretch_fifteen_and_sixteen(ctest_t *test) {
    size_t len;
    CHECK(test, test_setup());
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%.15s\n", test_acc);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_CLEAN);
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%.16s\n", test_acc);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_FOUND);
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%.15s\n", test_id_tail);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_CLEAN);
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%.16s\n", test_id_tail);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_FOUND);
    test_cleanup();
}

static void t_login_ignored_parts_and_other_fields_are_clean(ctest_t *test) {
    size_t len;
    CHECK(test, test_setup());
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%s\n+%s\n+%s\n+%s\n",
                           test_id_head, test_cam_id_head, test_client, test_addr);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_CLEAN);
    len = (size_t)snprintf(test_body, sizeof test_body, "{\"note\":\"%s %s %s %s\"}",
                           test_id_head, test_cam_id_head, test_client, test_addr);
    CHECK(test, test_write_file(test_report, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_CLEAN);
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%s\n", test_id_full);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_FOUND);
    len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%s\n", test_cam_id_full);
    CHECK(test, test_write_file(test_patch, test_body, len));
    CHECK_EQ_U64(test, test_scan_with(test_login, test_patch, test_report, NULL), SCAN_FOUND);
    test_cleanup();
}

static bool test_patch_expect(const char *text, size_t len, uint8_t want) {
    return test_write_file(test_patch, text, len) && test_scan_with(test_login, test_patch, test_report, NULL) == want;
}

static bool test_patch_line_expect(const char *line, uint8_t want) {
    size_t len = (size_t)snprintf(test_body, sizeof test_body, "diff --git a/x b/x\n+%s\n", line);
    return test_patch_expect(test_body, len, want);
}

static bool test_report_expect(const char *text, size_t len, uint8_t want) {
    return test_write_file(test_report, text, len) && test_scan_with(test_login, test_patch, test_report, NULL) == want;
}

static void t_login_renewed_tokens_are_found(ctest_t *test) {
    CHECK(test, test_setup());
    CHECK(test, test_patch_line_expect(test_ya_short, SCAN_CLEAN));
    CHECK(test, test_patch_line_expect(test_ya_hit, SCAN_FOUND));
    CHECK(test, test_patch_line_expect(test_rf_short, SCAN_CLEAN));
    CHECK(test, test_patch_line_expect(test_rf_hit, SCAN_FOUND));
    test_cleanup();
}

static void t_login_renewed_wrapped_and_escaped(ctest_t *test) {
    CHECK(test, test_setup());
    CHECK(test, test_patch_expect(test_ya_wrap, sizeof test_ya_wrap - 1u, SCAN_FOUND));
    CHECK(test, test_patch_expect(test_rf_wrap, sizeof test_rf_wrap - 1u, SCAN_FOUND));
    CHECK(test, test_write_file(test_patch, "diff --git a/x b/x\n+ok\n", 23u));
    CHECK(test, test_report_expect(test_ya_esc, sizeof test_ya_esc - 1u, SCAN_FOUND));
    CHECK(test, test_report_expect(test_rf_esc, sizeof test_rf_esc - 1u, SCAN_FOUND));
    test_cleanup();
}

static size_t test_fill_nested(uint32_t depth, char *dst) {
    static const char pair[] = "\"refresh_token\":\"fake-refresh-tk-fedcba9876543210\"";
    size_t used = 0;
    for (uint32_t idx = 0; idx < depth; idx++) {
        dst[used++] = '{';
        if (idx + 1u < depth) {
            memcpy(dst + used, "\"a\":", 4u);
            used += 4u;
        }
    }
    memcpy(dst + used, pair, sizeof pair - 1u);
    used += sizeof pair - 1u;
    for (uint32_t idx = 0; idx < depth; idx++) dst[used++] = '}';
    dst[used] = '\0';
    return used;
}

typedef struct test_fault {
    uint8_t code;
    const char *text;
} test_fault;

static const test_fault test_faults[] = {
    {SCAN_LOGIN_NO_JSON, ""},
    {SCAN_LOGIN_NO_JSON, "{} {}"},
    {SCAN_LOGIN_NO_JSON, "refresh_token=fake-refresh-tk-fedcba9876543210"},
    {SCAN_LOGIN_NO_JSON, "{\"refresh_token\":\"fake-refresh-tk-fedcba9876543210\""},
    {SCAN_LOGIN_NO_REFRESH, "{}"},
    {SCAN_LOGIN_NO_REFRESH, "{\"access_token\":\"fake-access-tok-0123456789ABCDEF\"}"},
    {SCAN_LOGIN_NO_REFRESH, "{\"refresh\":\"fake-refresh-tk-fedcba9876543210\"}"},
    {SCAN_LOGIN_BAD_TOKEN, "{\"refresh_token\":\"0123456789abcde\"}"},
    {SCAN_LOGIN_BAD_TOKEN, "{\"refresh_token\":\"fake refresh tk fedcba98\"}"},
    {SCAN_LOGIN_TOO_MANY,
     "{\"refresh_token\":\"tok0000000000001\",\"a\":{\"access_token\":\"tok0000000000002\"},\"b\":{\"access_token\":\"tok0000000000003\"},"
     "\"c\":{\"access_token\":\"tok0000000000004\"},\"d\":{\"access_token\":\"tok0000000000005\"},\"e\":{\"access_token\":\"tok0000000000006\"},"
     "\"f\":{\"access_token\":\"tok0000000000007\"},\"g\":{\"access_token\":\"tok0000000000008\"},\"h\":{\"access_token\":\"tok0000000000009\"}}"},
};

static uint8_t test_whole_scan(char *login) {
    char *words[] = {test_prog, test_flag, login, test_patch, test_report};
    bool silent = false;
    uint8_t code = test_run_quiet(5, words, &silent);
    return silent ? code : UINT8_MAX;
}

static void t_login_file_validation_and_limits(ctest_t *test) {
    CHECK(test, test_setup());
    CHECK_EQ_U64(test, test_check_only(test_login), SCAN_CLEAN);
    CHECK_EQ_U64(test, test_check_only(test_missing), SCAN_LOGIN_NO_FILE);
    CHECK_EQ_U64(test, test_check_only(test_sub), SCAN_LOGIN_NO_FILE);
    CHECK_EQ_U64(test, test_whole_scan(test_missing), SCAN_UNCHECKED);
    for (size_t idx = 0; idx < sizeof test_faults / sizeof test_faults[0]; idx++) {
        CHECK(test, test_write_file(test_bad_file, test_faults[idx].text, strlen(test_faults[idx].text)));
        CHECK_EQ_U64(test, test_check_only(test_bad_file), test_faults[idx].code);
        CHECK_EQ_U64(test, test_whole_scan(test_bad_file), SCAN_UNCHECKED);
    }
    test_cleanup();
}

static void t_login_file_size_and_depth_limits(ctest_t *test) {
    size_t len = sizeof test_login_json - 1u;
    CHECK(test, test_setup());
    memcpy(test_buf, test_login_json, len);
    memset(test_buf + len, ' ', TEST_FILE_EXACT - len);
    CHECK(test, test_write_file(test_bad_file, test_buf, TEST_FILE_EXACT));
    CHECK_EQ_U64(test, test_check_only(test_bad_file), SCAN_CLEAN);
    test_buf[TEST_FILE_EXACT] = ' ';
    CHECK(test, test_write_file(test_bad_file, test_buf, TEST_FILE_OVER));
    CHECK_EQ_U64(test, test_check_only(test_bad_file), SCAN_LOGIN_TOO_LONG);
    len = test_fill_nested(TEST_DEPTH_OK, test_buf);
    CHECK(test, test_write_file(test_bad_file, test_buf, len));
    CHECK_EQ_U64(test, test_check_only(test_bad_file), SCAN_CLEAN);
    len = test_fill_nested(TEST_DEPTH_BAD, test_buf);
    CHECK(test, test_write_file(test_bad_file, test_buf, len));
    CHECK_EQ_U64(test, test_check_only(test_bad_file), SCAN_LOGIN_NO_JSON);
    test_cleanup();
}

static bool test_expect_unchecked(int32_t count, char *const *words) {
    bool silent = false;
    return test_run_quiet(count, words, &silent) == SCAN_UNCHECKED && silent;
}

static void t_login_flag_positions_are_checked(ctest_t *test) {
    char *no_file[] = {test_prog, test_flag};
    char *twice[] = {test_prog, test_flag, test_flag};
    char *twice_full[] = {test_prog, test_flag, test_login, test_flag, test_report};
    char *last[] = {test_prog, test_login, test_patch, test_report, test_flag};
    char *behind[] = {test_prog, test_patch, test_flag, test_login, test_report};
    CHECK(test, test_setup());
    CHECK(test, test_expect_unchecked(2, no_file));
    CHECK(test, test_expect_unchecked(3, twice));
    CHECK(test, test_expect_unchecked(5, twice_full));
    CHECK(test, test_expect_unchecked(5, last));
    CHECK(test, test_expect_unchecked(5, behind));
    test_cleanup();
}

CTEST_SUITE("scan_login_files", {"login_all_tokens_all_forms_all_files", t_login_all_tokens_all_forms_all_files},
            {"login_stretch_fifteen_and_sixteen", t_login_stretch_fifteen_and_sixteen},
            {"login_ignored_parts_and_other_fields_are_clean", t_login_ignored_parts_and_other_fields_are_clean},
            {"login_renewed_tokens_are_found", t_login_renewed_tokens_are_found},
            {"login_renewed_wrapped_and_escaped", t_login_renewed_wrapped_and_escaped},
            {"login_file_validation_and_limits", t_login_file_validation_and_limits},
            {"login_file_size_and_depth_limits", t_login_file_size_and_depth_limits},
            {"login_flag_positions_are_checked", t_login_flag_positions_are_checked})
