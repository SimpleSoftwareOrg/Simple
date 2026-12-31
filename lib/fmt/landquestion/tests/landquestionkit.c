#include "lib/fmt/landquestion/tests/landquestionkit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_TARGETS = 0x01, KIT_GONE = 0x21, KIT_RULES = 0x41, KIT_IMAGE = 0x61, KIT_PROGRAM = 0x81, KIT_JUDGE = 0xa1 };

landquestion_digest landquestionkit_digest(uint8_t first) {
    landquestion_digest digest;
    for (uint32_t place = 0; place < sizeof digest.bytes; place++) {
        digest.bytes[place] = testfit_low_u8(first + place);
    }
    return digest;
}

landquestion_digest landquestionkit_sum(core_str_t text) {
    landquestion_digest sum = {{0}};
    if (!sha256_of(text.ptr, text.len, sum.bytes)) abort();
    return sum;
}

bool landquestionkit_same(const landquestion_digest *left, const landquestion_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

void landquestionkit_question(landquestion *question) {
    *question = (landquestion){
        .use = LANDQUESTION_LATEST,
        .tree = core_str_from_cstr("git:0123456789abcdef0123456789abcdef01234567"),
        .tree_ahead = core_str_from_cstr("git:89abcdef0123456789abcdef0123456789abcdef"),
        .target_count = 37,
        .targets = landquestionkit_digest(KIT_TARGETS),
        .required_checks_ahead = 412,
        .gone_count = 2,
        .gone = landquestionkit_digest(KIT_GONE),
        .rules_ahead = landquestionkit_digest(KIT_RULES),
        .image_ahead = landquestionkit_digest(KIT_IMAGE),
        .program_ahead = landquestionkit_digest(KIT_PROGRAM),
        .judge = landquestionkit_digest(KIT_JUDGE),
    };
}

core_str_t landquestionkit_write(landquestionkit_text *text, landquestion *question) {
    if (!core_buf_init(&text->into, text->bytes, sizeof text->bytes) || landquestion_write(&text->into, question) != LANDQUESTION_FINE) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&text->into);
}

core_str_t landquestionkit_line(core_str_t written, size_t wanted) {
    core_str_t line = {NULL, 0};
    for (size_t place = 0; place <= wanted; place++) {
        core_str_halve(written, core_str_from_cstr("\n"), &line, &written);
    }
    return line;
}

core_str_t landquestionkit_with(landquestionkit_text *text, core_str_t written, const char *old, const char *fresh) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(written, core_str_from_cstr(old), &head, &tail) || !core_buf_init(&text->into, text->bytes, sizeof text->bytes)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&text->into, head);
    core_buf_put_str(&text->into, core_str_from_cstr(fresh));
    core_buf_put_str(&text->into, tail);
    return core_buf_str(&text->into);
}

landquestion_refusal landquestionkit_refused(core_str_t written) {
    static const landquestion zeros;
    static landquestion seen;
    landquestion_refusal refusal;
    memset(&seen, 1, sizeof seen);
    refusal = landquestion_read(written, &seen);
    return memcmp(&seen, &zeros, sizeof zeros) == 0 ? refusal : LANDQUESTION_FINE;
}
