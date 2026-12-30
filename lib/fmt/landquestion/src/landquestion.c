#include "lib/fmt/landquestion/landquestion.h"

#include <string.h>

#include "lib/fmt/landquestion/src/landquestion_rows.h"
#include "lib/fmt/landquestion/src/landquestion_values.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert((int)LANDQUESTION_DIGEST_BYTES == (int)SHA256_BYTES, "the digest is a SHA-256");

static landquestion_refusal landquestion_sum(core_str_t text, landquestion *question) {
    return sha256_of(text.ptr, text.len, question->digest.bytes) ? LANDQUESTION_FINE : LANDQUESTION_NO_HASH;
}

static landquestion_refusal landquestion_put(core_buf_t *into, landquestion *question) {
    size_t before = core_buf_len(into);
    landquestion_refusal refusal = landquestion_values_check(question);
    if (refusal != LANDQUESTION_FINE) {
        return refusal;
    }
    landquestion_rows_put(into, question);
    if (core_buf_overflow(into)) {
        return LANDQUESTION_NO_ROOM;
    }
    return landquestion_sum((core_str_t){core_buf_cstr(into) + before, core_buf_len(into) - before}, question);
}

landquestion_refusal landquestion_write(core_buf_t *into, landquestion *question) {
    size_t before = core_buf_len(into);
    landquestion_refusal refusal = landquestion_put(into, question);
    if (refusal != LANDQUESTION_FINE) {
        core_buf_truncate(into, before);
        memset(&question->digest, 0, sizeof question->digest);
    }
    return refusal;
}

static landquestion_refusal landquestion_take(core_str_t text, landquestion *question) {
    landquestion_refusal refusal = landquestion_rows_take(text, question);
    refusal = refusal == LANDQUESTION_FINE ? landquestion_values_check(question) : refusal;
    return refusal == LANDQUESTION_FINE ? landquestion_sum(text, question) : refusal;
}

landquestion_refusal landquestion_read(core_str_t text, landquestion *question) {
    landquestion_refusal refusal;
    memset(question, 0, sizeof *question);
    refusal = landquestion_take(text, question);
    if (refusal != LANDQUESTION_FINE) {
        memset(question, 0, sizeof *question);
    }
    return refusal;
}
