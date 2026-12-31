#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/claims/claims.h"
#include "lib/io/es256/es256.h"
#include "tools/quietpush/tests/qp_kit.h"

static qp_kit_room sign_room;
static char sign_rec[QP_KIT_BUF];
static uint8_t sign_head[CLAIMS_SEGMENT_MAX];
static uint8_t sign_body[CLAIMS_SEGMENT_MAX];
static uint8_t sign_raw[QP_SIG_BYTES];
static uint8_t sign_pub[QP_POINT_BYTES];
static uint8_t sign_work[ES256_WORK_BYTES];
static uint8_t sign_der[128];
static es256_key_t sign_key;
static char sign_want_body[256];

static size_t der_int(const uint8_t half[QP_HALF_BYTES], uint8_t out[QP_HALF_BYTES + 3]) {
    size_t skip = 0;
    while (skip + 1 < QP_HALF_BYTES && half[skip] == 0) skip += 1;
    size_t len = QP_HALF_BYTES - skip;
    bool pad = (half[skip] & 0x80) != 0;
    out[0] = 0x02;
    out[1] = (uint8_t)(len + (pad ? 1 : 0));
    if (pad) out[2] = 0x00;
    memcpy(out + 2 + (pad ? 1 : 0), half + skip, len);
    return 2 + len + (pad ? 1 : 0);
}

static size_t raw_to_der(const uint8_t raw[QP_SIG_BYTES], uint8_t out[128]) {
    size_t left_len = der_int(raw, out + 2);
    size_t right_len = der_int(raw + QP_HALF_BYTES, out + 2 + left_len);
    out[0] = 0x30;
    out[1] = (uint8_t)(left_len + right_len);
    return 2 + left_len + right_len;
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
    es256_work_t work = {sign_work, sizeof sign_work, 0};
    CHECK_EQ_I64(test, claims_split(token, &parts), CLAIMS_OK);
    CHECK_EQ_I64(test, claims_decode(parts.header, sign_head, sizeof sign_head, &head_len), CLAIMS_OK);
    CHECK_EQ_MEM(test, sign_head, head_len, "{\"typ\":\"JWT\",\"alg\":\"ES256\"}", 27);
    CHECK_EQ_I64(test, claims_decode(parts.payload, sign_body, sizeof sign_body, &body_len), CLAIMS_OK);
    int32_t wlen = snprintf(sign_want_body, sizeof sign_want_body, "{\"aud\":\"http://127.0.0.1:%u\",\"exp\":%d,\"sub\":\"https://example.org\"}",
                            sign_room.port, QP_KIT_NOW + QP_TOKEN_SECONDS);
    CHECK(test, wlen > 0);
    CHECK_EQ_MEM(test, sign_body, body_len, sign_want_body, (size_t)wlen);
    CHECK_EQ_I64(test, claims_decode(parts.signature, sign_raw, sizeof sign_raw, &sig_len), CLAIMS_OK);
    CHECK_EQ_U64(test, sig_len, QP_SIG_BYTES);
    CHECK_EQ_I64(test, claims_decode(point, sign_pub, sizeof sign_pub, &pub_len), CLAIMS_OK);
    CHECK(test, pub_len == QP_POINT_BYTES && sign_pub[0] == 0x04);
    CHECK_EQ_I64(test, es256_key_set(&sign_key, sign_pub + 1, sign_pub + 1 + QP_HALF_BYTES), ES256_OK);
    size_t der_len = raw_to_der(sign_raw, sign_der);
    CHECK_EQ_I64(test, es256_verify(&sign_key, (es256_bytes_t){(const uint8_t *)parts.signed_part.ptr, parts.signed_part.len},
                                    (es256_bytes_t){sign_der, der_len}, &work), ES256_OK);
}

static void test_signature_es256_verified(ctest_t *test) {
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

CTEST_SUITE("qp_sign", {"signature_es256_verified", test_signature_es256_verified})
