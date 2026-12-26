#include "lib/io/es256/src/es256_form.h"

enum { TAG_SEQUENCE = 0x30, TAG_INTEGER = 0x02, HEAD_BYTES = 2, SIGN_BIT = 0x80 };

static bool number_ok(const uint8_t *bytes, size_t size) {
    if (size == 0 || (bytes[0] & SIGN_BIT) != 0) {
        return false;
    }
    if (bytes[0] != 0) {
        return size <= ES256_COORDINATE_BYTES;
    }
    return size > 1 && size <= ES256_COORDINATE_BYTES + 1 && (bytes[1] & SIGN_BIT) != 0;
}

static bool number_take(es256_bytes_t *rest, es256_bytes_t *number) {
    if (rest->size < HEAD_BYTES || rest->bytes[0] != TAG_INTEGER || rest->bytes[1] > rest->size - HEAD_BYTES) {
        return false;
    }
    number->bytes = rest->bytes + HEAD_BYTES;
    number->size = rest->bytes[1];
    rest->bytes = number->bytes + number->size;
    rest->size -= HEAD_BYTES + number->size;
    return number_ok(number->bytes, number->size);
}

bool es256_form_read(es256_bytes_t signature, es256_bytes_t *first, es256_bytes_t *second) {
    es256_bytes_t rest;
    if (signature.size < HEAD_BYTES || signature.size > ES256_SIGNATURE_MAX_BYTES ||
        signature.bytes[0] != TAG_SEQUENCE || signature.bytes[1] != signature.size - HEAD_BYTES) {
        return false;
    }
    rest = (es256_bytes_t){signature.bytes + HEAD_BYTES, signature.size - HEAD_BYTES};
    return number_take(&rest, first) && number_take(&rest, second) && rest.size == 0;
}
