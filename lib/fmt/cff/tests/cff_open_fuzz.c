#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/cff/cff.h"
#include "lib/fmt/cff/tests/cff_builder.h"

static cff_face_t cff_open_fuzz_face;
static cff_outline_t cff_open_fuzz_outline;
static uint8_t cff_open_fuzz_seed_buf[1024];
static bool cff_open_fuzz_seeded;

static void cff_open_fuzz_glyph(uint32_t glyph) {
    cff_open_fuzz_outline.count = 7u;
    cff_rc_t out_rc = cff_outline(&cff_open_fuzz_face, glyph, &cff_open_fuzz_outline);
    if (out_rc != CFF_OK) {
        if (cff_open_fuzz_outline.count != 0u) {
            abort();
        }
        return;
    }
    if (cff_open_fuzz_outline.count == 0u || cff_open_fuzz_outline.count > CFF_STEPS_MAX) {
        abort();
    }
    for (uint32_t slot = 0u; slot < cff_open_fuzz_outline.count; slot++) {
        if ((uint32_t)cff_open_fuzz_outline.steps[slot].kind > 2u) {
            abort();
        }
    }
}

static void cff_open_fuzz_check(const uint8_t *data, size_t size) {
    cff_rc_t open_rc = cff_open(&cff_open_fuzz_face, data, size);
    if (open_rc != CFF_OK) {
        return;
    }
    uint32_t limit = cff_open_fuzz_face.charstrings.count;
    if (limit > 4u) {
        limit = 4u;
    }
    for (uint32_t glyph = 0u; glyph < limit; glyph++) {
        cff_open_fuzz_glyph(glyph);
    }
}

static void cff_open_fuzz_seed(void) {
    const uint8_t box[] = {149, 159, 21, 189, 139, 5, 169, 6, 139, 119, 5, 109, 7, 14};
    const uint8_t curves[] = {
        139, 139, 21, 149, 149, 149, 149, 141, 30, 149, 149, 144, 149, 149, 149, 149, 12, 34, 14
    };
    cff_bytes_t glyphs[2] = {{box, sizeof box}, {curves, sizeof curves}};
    cff_buf_t buf;
    cff_buf_init(&buf, cff_open_fuzz_seed_buf, sizeof cff_open_fuzz_seed_buf);
    if (cff_build_simple_table(&buf, glyphs, 2u)) {
        cff_open_fuzz_check(buf.bytes, buf.length);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!cff_open_fuzz_seeded) {
        cff_open_fuzz_seed();
        cff_open_fuzz_seeded = true;
    }
    cff_open_fuzz_check(data, size);
    return 0;
}
