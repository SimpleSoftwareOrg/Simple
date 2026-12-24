#include "lib/io/es256/es256.h"

#include <stdbool.h>
#include <string.h>

#include "mbedtls/ecdsa.h"
#include "mbedtls/ecp.h"
#include "mbedtls/sha256.h"

#include "lib/io/es256/src/es256_form.h"
#include "lib/io/es256/src/es256_heap.h"

enum { DIGEST_BYTES = 32, POINT_BYTES = 1 + 2 * ES256_COORDINATE_BYTES, POINT_PLAIN = 0x04, KEY_WORK_BYTES = 384 };

typedef struct curve_key_t {
    mbedtls_ecp_group group;
    mbedtls_ecp_point point;
} curve_key_t;

typedef struct claim_t {
    es256_bytes_t first;
    es256_bytes_t second;
    uint8_t digest[DIGEST_BYTES];
} claim_t;

static es256_rc_t code_of(int answer, int refusal, es256_rc_t refused) {
    if (answer == 0) {
        return ES256_OK;
    }
    return answer == refusal ? refused : ES256_E_CRYPTO;
}

static es256_rc_t curve_key_load(curve_key_t *loaded, const uint8_t *x, const uint8_t *y) {
    uint8_t point[POINT_BYTES];
    int answer;
    point[0] = POINT_PLAIN;
    memcpy(point + 1, x, ES256_COORDINATE_BYTES);
    memcpy(point + 1 + ES256_COORDINATE_BYTES, y, ES256_COORDINATE_BYTES);
    answer = mbedtls_ecp_group_load(&loaded->group, MBEDTLS_ECP_DP_SECP256R1);
    if (answer == 0) {
        answer = mbedtls_ecp_point_read_binary(&loaded->group, &loaded->point, point, sizeof point);
    }
    if (answer == 0) {
        answer = mbedtls_ecp_check_pubkey(&loaded->group, &loaded->point);
    }
    return code_of(answer, MBEDTLS_ERR_ECP_INVALID_KEY, ES256_E_KEY);
}

static es256_rc_t claim_check(curve_key_t *loaded, const claim_t *claim) {
    mbedtls_mpi first;
    mbedtls_mpi second;
    int answer;
    mbedtls_mpi_init(&first);
    mbedtls_mpi_init(&second);
    answer = mbedtls_mpi_read_binary(&first, claim->first.bytes, claim->first.size);
    if (answer == 0) {
        answer = mbedtls_mpi_read_binary(&second, claim->second.bytes, claim->second.size);
    }
    if (answer == 0) {
        answer = mbedtls_ecdsa_verify(&loaded->group, claim->digest, DIGEST_BYTES, &loaded->point, &first, &second);
    }
    mbedtls_mpi_free(&second);
    mbedtls_mpi_free(&first);
    return code_of(answer, MBEDTLS_ERR_ECP_VERIFY_FAILED, ES256_E_BAD);
}

static es256_rc_t check_in_heap(es256_heap_t *heap, const uint8_t *x, const uint8_t *y, const claim_t *claim) {
    curve_key_t loaded;
    es256_rc_t code;
    mbedtls_ecp_group_init(&loaded.group);
    mbedtls_ecp_point_init(&loaded.point);
    code = curve_key_load(&loaded, x, y);
    if (code == ES256_OK && claim != NULL) {
        code = claim_check(&loaded, claim);
    }
    mbedtls_ecp_point_free(&loaded.point);
    mbedtls_ecp_group_free(&loaded.group);
    return heap->refused ? ES256_E_MEMORY : code;
}

es256_rc_t es256_key_set(es256_key_t *key, const uint8_t x[ES256_COORDINATE_BYTES],
                         const uint8_t y[ES256_COORDINATE_BYTES]) {
    _Alignas(ES256_HEAP_ALIGN) uint8_t work[KEY_WORK_BYTES];
    es256_heap_t heap;
    es256_rc_t code;
    if (key == NULL || x == NULL || y == NULL) {
        return ES256_E_ARG;
    }
    if (!es256_heap_enter(&heap, work, sizeof work)) {
        return ES256_E_CRYPTO;
    }
    code = check_in_heap(&heap, x, y, NULL);
    es256_heap_leave();
    if (code == ES256_OK) {
        memmove(key->x, x, sizeof key->x);
        memmove(key->y, y, sizeof key->y);
    }
    return code;
}

static bool arguments_ok(const es256_key_t *key, es256_bytes_t message, es256_bytes_t signature,
                         const es256_work_t *work) {
    return key != NULL && signature.bytes != NULL && (message.bytes != NULL || message.size == 0) &&
           (work->bytes != NULL || work->size == 0);
}

static es256_rc_t check_in_work(const es256_key_t *key, const claim_t *claim, es256_work_t *work) {
    es256_heap_t heap;
    es256_rc_t code;
    if (!es256_heap_enter(&heap, work->bytes, work->size)) {
        return ES256_E_CRYPTO;
    }
    code = check_in_heap(&heap, key->x, key->y, claim);
    es256_heap_leave();
    work->used = es256_heap_used(&heap);
    return code;
}

es256_rc_t es256_verify(const es256_key_t *key, es256_bytes_t message, es256_bytes_t signature, es256_work_t *work) {
    claim_t claim;
    if (work == NULL) {
        return ES256_E_ARG;
    }
    work->used = 0;
    if (!arguments_ok(key, message, signature, work)) {
        return ES256_E_ARG;
    }
    if (!es256_form_read(signature, &claim.first, &claim.second)) {
        return ES256_E_FORM;
    }
    if (mbedtls_sha256(message.bytes, message.size, claim.digest, 0) != 0) {
        return ES256_E_CRYPTO;
    }
    return check_in_work(key, &claim, work);
}
