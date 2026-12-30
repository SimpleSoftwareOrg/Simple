/* Tests for httpreq.h: http_request_write_with, product/version and field-name rules. Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define PRE "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: "
#define POST "Accept: */*\r\nConnection: close\r\n\r\n"

static char g_store[4096];
static char g_want[4096];
static char g_big[128];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};
static const char g_prodset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._+-";
static const char g_tokset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!#$%&'*+-.^_`|~";

static bool in_set(const char *set, unsigned c) { return c != 0 && strchr(set, (int)c) != NULL; }

static http_status_t call(const http_get_options_t *options) {
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    core_buf_put(&g_b, "pre", 3);
    return http_request_write_with(&g_b, &g_url, options);
}

static void ok_req(ctest_t *t, const http_get_options_t *options, const char *ua, const char *fields) {
    int w = snprintf(g_want, sizeof g_want, "pre%s%s\r\n%s%s", PRE, ua, fields, POST);
    CHECK_EQ_I64(t, call(options), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), (size_t)w);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), g_want);
    CHECK(t, !core_buf_overflow(&g_b));
}

static void bad_req(ctest_t *t, const http_get_options_t *options) {
    CHECK_EQ_I64(t, call(options), HTTP_E_INVALID);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3);
    CHECK(t, !core_buf_overflow(&g_b));
}

#define CALL_OPTS(p, v, f, n) call(&(http_get_options_t){(p), (v), (f), (n)})
#define OK_REQ(t, p, v, f, n, ua, fields) ok_req((t), &(http_get_options_t){(p), (v), (f), (n)}, (ua), (fields))
#define BAD_REQ(t, p, v, f, n) bad_req((t), &(http_get_options_t){(p), (v), (f), (n)})

static void ok_name(ctest_t *t, core_str_t name) {
    http_field_t f;
    int w;
    f.name = name;
    f.value = LIT("v");
    w = snprintf(g_want, sizeof g_want, "pre%sp/v\r\n%.*s: v\r\n%s", PRE, (int)name.len, name.ptr, POST);
    CHECK_EQ_I64(t, CALL_OPTS(LIT("p"), LIT("v"), &f, 1), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), (size_t)w);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), g_want);
}

static void bad_name(ctest_t *t, core_str_t name) {
    http_field_t f;
    f.name = name;
    f.value = LIT("v");
    BAD_REQ(t, LIT("p"), LIT("v"), &f, 1);
}

static void t_product_version_length(ctest_t *t) {
    size_t n;
    memset(g_big, 'a', sizeof g_big);
    for (n = 0; n <= 66; n++) {
        core_str_t s = {g_big, n};
        char ua[160];
        if (n >= 1 && n <= 64) {
            (void)snprintf(ua, sizeof ua, "%.*s/v", (int)n, g_big);
            OK_REQ(t, s, LIT("v"), NULL, 0, ua, "");
            (void)snprintf(ua, sizeof ua, "p/%.*s", (int)n, g_big);
            OK_REQ(t, LIT("p"), s, NULL, 0, ua, "");
        } else {
            BAD_REQ(t, s, LIT("v"), NULL, 0);
            BAD_REQ(t, LIT("p"), s, NULL, 0);
        }
    }
}

static void t_product_version_bytes(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char one[1], mid[5] = {'a', 'b', 0, 'c', 'd'}, ua[16];
        core_str_t s1, s5;
        one[0] = (char)c;
        mid[2] = (char)c;
        s1 = (core_str_t){one, 1};
        s5 = (core_str_t){mid, 5};
        if (in_set(g_prodset, c)) {
            (void)snprintf(ua, sizeof ua, "%c/v", (int)c);
            OK_REQ(t, s1, LIT("v"), NULL, 0, ua, "");
            (void)snprintf(ua, sizeof ua, "p/%c", (int)c);
            OK_REQ(t, LIT("p"), s1, NULL, 0, ua, "");
            (void)snprintf(ua, sizeof ua, "ab%ccd/v", (int)c);
            OK_REQ(t, s5, LIT("v"), NULL, 0, ua, "");
        } else {
            BAD_REQ(t, s1, LIT("v"), NULL, 0);
            BAD_REQ(t, LIT("p"), s1, NULL, 0);
            BAD_REQ(t, s5, LIT("v"), NULL, 0);
            BAD_REQ(t, LIT("p"), s5, NULL, 0);
        }
    }
}

static void t_product_version_control_positions(ctest_t *t) {
    static const char bad[] = {'\r', '\n', '\0', '\x7f', '\x1f', ' ', '\t'};
    size_t i, pos;
    for (i = 0; i < sizeof bad; i++) {
        for (pos = 0; pos < 5; pos++) {
            char s[5] = {'a', 'b', 'c', 'd', 'e'};
            core_str_t slice = {s, 5};
            s[pos] = bad[i];
            BAD_REQ(t, slice, LIT("v"), NULL, 0);
            BAD_REQ(t, LIT("p"), slice, NULL, 0);
        }
    }
    OK_REQ(t, LIT("abcde"), LIT("abcde"), NULL, 0, "abcde/abcde", "");
}

static void t_name_length(ctest_t *t) {
    size_t n;
    memset(g_big, 'N', sizeof g_big);
    for (n = 0; n <= 66; n++) {
        core_str_t s = {g_big, n};
        if (n >= 1 && n <= 64) {
            ok_name(t, s);
        } else {
            bad_name(t, s);
        }
    }
}

/* Every byte 0..255 alone, and at the first, middle and last position of a name: accepted iff an RFC 9110 token
 * character (no ':', SP, HTAB, controls, DEL, >= 0x80). */
static void t_name_bytes(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char nm[5];
        size_t pos;
        bool good = in_set(g_tokset, c);
        nm[0] = (char)c;
        if (good) ok_name(t, (core_str_t){nm, 1}); else bad_name(t, (core_str_t){nm, 1});
        for (pos = 0; pos < 5; pos += 2) {
            memcpy(nm, "Xa-Yz", 5);
            nm[pos] = (char)c;
            if (good) ok_name(t, (core_str_t){nm, 5}); else bad_name(t, (core_str_t){nm, 5});
        }
    }
}

static void t_name_control_and_colon(ctest_t *t) {
    static const char bad[] = {'\r', '\n', '\0', '\x7f', '\x1f', ' ', '\t', ':'};
    size_t i, pos;
    for (i = 0; i < sizeof bad; i++) {
        for (pos = 0; pos < 5; pos++) {
            char s[5] = {'X', '-', 'A', 'b', 'c'};
            s[pos] = bad[i];
            bad_name(t, (core_str_t){s, 5});
        }
    }
    ok_name(t, LIT("X-Abc"));
}

static void check_reserved_case(ctest_t *t, const char *name) {
    size_t n = strlen(name);
    char variants[4][32];
    char longer[40], prefixed[40];
    size_t k;
    for (k = 0; k < n; k++) {
        char c = name[k];
        char lo = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        char up = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
        variants[0][k] = lo;
        variants[1][k] = up;
        variants[2][k] = (k % 2 == 0) ? lo : up;
        variants[3][k] = (k % 2 == 0) ? up : lo;
    }
    bad_name(t, (core_str_t){name, n});
    for (k = 0; k < 4; k++) {
        bad_name(t, (core_str_t){variants[k], n});
    }
    (void)snprintf(longer, sizeof longer, "%sX", name);
    (void)snprintf(prefixed, sizeof prefixed, "X%s", name);
    ok_name(t, (core_str_t){longer, n + 1});
    ok_name(t, (core_str_t){prefixed, n + 1});
    ok_name(t, (core_str_t){name, n - 1});
}

static void t_reserved_names(ctest_t *t) {
    static const char *const names[6] = {"Host", "User-Agent", "Accept", "Connection", "Content-Length",
                                         "Transfer-Encoding"};
    size_t i;
    for (i = 0; i < 6; i++) {
        check_reserved_case(t, names[i]);
    }
    ok_name(t, LIT("Accept-Language"));
    ok_name(t, LIT("Authorization"));
    ok_name(t, LIT("Content-Type"));
    ok_name(t, LIT("Transfer-Encodin"));
}

static void t_bad_field_any_position(ctest_t *t) {
    static const char *const nm[8] = {"F0", "F1", "F2", "F3", "F4", "F5", "F6", "F7"};
    static const char *const badn[3] = {"Host", "F:", ""};
    static http_field_t f[8];
    size_t pos, k, b;
    for (k = 0; k < 8; k++) f[k] = (http_field_t){{nm[k], 2}, {"v", 1}};
    CHECK_EQ_I64(t, CALL_OPTS(LIT("p"), LIT("v"), f, 8), HTTP_OK);
    for (pos = 0; pos < 8; pos++) {
        for (b = 0; b < 3; b++) {
            http_field_t save = f[pos];
            f[pos].name = (core_str_t){badn[b], strlen(badn[b])};
            BAD_REQ(t, LIT("p"), LIT("v"), f, 8);
            f[pos] = save;
            CHECK_EQ_I64(t, CALL_OPTS(LIT("p"), LIT("v"), f, 8), HTTP_OK);
        }
    }
}

CTEST_SUITE("http_request_with_name",
            { "product_version_length", t_product_version_length },
            { "product_version_bytes", t_product_version_bytes },
            { "product_version_control_positions", t_product_version_control_positions },
            { "name_length", t_name_length },
            { "name_bytes", t_name_bytes },
            { "name_control_and_colon", t_name_control_and_colon },
            { "reserved_names", t_reserved_names },
            { "bad_field_any_position", t_bad_field_any_position })
