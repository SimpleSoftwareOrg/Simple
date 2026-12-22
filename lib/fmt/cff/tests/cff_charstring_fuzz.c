#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/cff/cff.h"
#include "lib/fmt/cff/tests/cff_builder.h"

enum {
    CFF_CS_FUZZ_MAX_INPUT = 4096,
    CFF_CS_FUZZ_TABLE_CAP = 8192
};

static uint8_t cff_cs_fuzz_table[CFF_CS_FUZZ_TABLE_CAP];
static cff_face_t cff_cs_fuzz_face;
static cff_outline_t cff_cs_fuzz_outline;

static void cff_cs_fuzz_verify(const cff_table_cfg_t *cfg) {
    cff_buf_t buf;
    cff_buf_init(&buf, cff_cs_fuzz_table, sizeof cff_cs_fuzz_table);
    if (!cff_build_table(&buf, cfg)) {
        abort();
    }
    if (cff_open(&cff_cs_fuzz_face, buf.bytes, buf.length) != CFF_OK) {
        abort();
    }
    cff_cs_fuzz_outline.count = 5u;
    cff_rc_t status = cff_outline(&cff_cs_fuzz_face, 0u, &cff_cs_fuzz_outline);
    if (status == CFF_OK) {
        if (cff_cs_fuzz_outline.count == 0u || cff_cs_fuzz_outline.count > CFF_STEPS_MAX) {
            abort();
        }
        for (uint32_t slot = 0u; slot < cff_cs_fuzz_outline.count; slot++) {
            if ((uint32_t)cff_cs_fuzz_outline.steps[slot].kind > 2u) {
                abort();
            }
        }
    } else if (cff_cs_fuzz_outline.count != 0u) {
        abort();
    }
}

static void cff_cs_fuzz_single(const uint8_t *data, size_t size) {
    cff_bytes_t glyph = {data, size};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.idx_off_size = (size > 200u) ? 2u : 1u;
    cff_cs_fuzz_verify(&cfg);
}

static void cff_cs_fuzz_with_subrs(const uint8_t *data, size_t size) {
    size_t third = size / 3u;
    size_t two_thirds = third * 2u;
    cff_bytes_t gsubr = {data, third};
    cff_bytes_t lsubr = {data + third, two_thirds - third};
    cff_bytes_t glyph = {data + two_thirds, size - two_thirds};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.idx_off_size = (size > 200u) ? 2u : 1u;
    cfg.empty_private = false;
    cfg.has_local_subrs = true;
    cfg.gsubrs = &gsubr;
    cfg.gsubr_count = 1u;
    cfg.lsubrs = &lsubr;
    cfg.lsubr_count = 1u;
    cff_cs_fuzz_verify(&cfg);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > CFF_CS_FUZZ_MAX_INPUT) {
        size = CFF_CS_FUZZ_MAX_INPUT;
    }
    cff_cs_fuzz_single(data, size);
    if (size >= 3u) {
        cff_cs_fuzz_with_subrs(data, size);
    }
    return 0;
}
