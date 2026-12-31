#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/claims/claims.h"
#include "tools/quietpush/tests/qp_kit.h"

static qp_kit_room sign_room;
static char sign_rec[QP_KIT_BUF];
static uint8_t sign_head[CLAIMS_SEGMENT_MAX];
static uint8_t sign_body[CLAIMS_SEGMENT_MAX];
static uint8_t sign_raw[QP_SIG_BYTES];
static uint8_t sign_pub[QP_POINT_BYTES];
static char sign_want_body[256];

static bool sign_point_ok(const uint8_t point[QP_POINT_BYTES]) {
    size_t index;
    if (point[0] != 0x04) return false;
    for (index = 1; index < QP_POINT_BYTES; index += 1) {
        if (point[index] != (uint8_t)(0x20 + index - 1)) return false;
    }
    return true;
}

static bool sign_raw_ok(const uint8_t raw[QP_SIG_BYTES]) {
    size_t index;
    for (index = 0; index + 1 < QP_HALF_BYTES; index += 1) {
        if (raw[index] != 0 || raw[QP_HALF_BYTES + index] != 0) return false;
    }
    return raw[QP_HALF_BYTES - 1] == 0x2a && raw[QP_SIG_BYTES - 1] == 0x9b;
}

static bool extract_vapid(const char *rec, core_str_t *token, core_str_t *point) {
    const char *start = strstr(rec, "vapid t=");
    if (start == NULL) return false;
    start += 8;
    const char *mid = strstr(start, ", k=");
    if (mid == NULL) return false;
    const char *end = strpbrk(mid + 4, "\r\n");
    if (end == NULL) return false;
    *token = (core_str_t){start, (size_t)(mid - start)};
    *point = (core_str_t){mid + 4, (size_t)(end - (mid + 4))};
    return true;
}

static void check_token_and_sig(ctest_t *test, core_str_t token, core_str_t point) {
    claims_parts_t parts;
    size_t head_len = 0, body_len = 0, sig_len = 0, pub_len = 0;
    int32_t wlen;
    CHECK_EQ_I64(test, claims_split(token, &parts), CLAIMS_OK);
    CHECK_EQ_I64(test, claims_decode(parts.header, sign_head, sizeof sign_head, &head_len), CLAIMS_OK);
    CHECK_EQ_MEM(test, sign_head, head_len, "{\"typ\":\"JWT\",\"alg\":\"ES256\"}", 27);
    CHECK_EQ_I64(test, claims_decode(parts.payload, sign_body, sizeof sign_body, &body_len), CLAIMS_OK);
    wlen = snprintf(sign_want_body, sizeof sign_want_body, "{\"aud\":\"http://127.0.0.1:%u\",\"exp\":%d,\"sub\":\"https://example.org\"}",
                    sign_room.port, QP_KIT_NOW + QP_TOKEN_SECONDS);
    CHECK(test, wlen > 0);
    CHECK_EQ_MEM(test, sign_body, body_len, sign_want_body, (size_t)wlen);
    CHECK_EQ_I64(test, claims_decode(parts.signature, sign_raw, sizeof sign_raw, &sig_len), CLAIMS_OK);
    CHECK_EQ_U64(test, sig_len, QP_SIG_BYTES);
    CHECK(test, sign_raw_ok(sign_raw));
    CHECK_EQ_I64(test, claims_decode(point, sign_pub, sizeof sign_pub, &pub_len), CLAIMS_OK);
    CHECK(test, pub_len == QP_POINT_BYTES && sign_point_ok(sign_pub));
}

static void test_token_and_fixed_key(ctest_t *test) {
    core_str_t token, point;
    qp_kit_init(&sign_room, "sign");
    qp_kit_make_key(&sign_room);
    qp_kit_phone(&sign_room, "one", NULL);
    qp_kit_write_settings(&sign_room, "line alarm\nhost 127[.]0[.]0[.]1\n");
    CHECK_EQ_I64(test, qp_kit_run(&sign_room, true, QP_KIT_NOW), QP_DONE);
    (void)qp_kit_read(sign_room.rec, sign_rec, sizeof sign_rec);
    CHECK(test, extract_vapid(sign_rec, &token, &point));
    check_token_and_sig(test, token, point);
    qp_kit_clean(&sign_room);
}

CTEST_SUITE("qp_sign", {"token_and_fixed_key", test_token_and_fixed_key})
