#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/pngrows/fixture_ancillary.h"
#include "lib/fmt/pngrows/fixture_filters_3x5.h"
#include "lib/fmt/pngrows/fixture_rgb_1x1.h"
#include "lib/fmt/pngrows/fixture_rgba_1x1.h"
#include "lib/fmt/pngrows/fixture_split_idat.h"
#include "lib/fmt/pngrows/pngrows.h"

typedef struct pngrows_fuzz_sink_t {
    uint32_t calls;
    uint32_t bad_order;
    uint32_t bad_length;
    size_t last_length;
} pngrows_fuzz_sink_t;

static pngrows_work_t pngrows_fuzz_work;
static bool pngrows_fuzz_seeded;

static bool pngrows_fuzz_sink(void *context, uint32_t row, const uint8_t *rgb, size_t length) {
    pngrows_fuzz_sink_t *state = context;
    if (row != state->calls) {
        state->bad_order++;
    }
    if (length == 0u || length > 3u * PNGROWS_WIDTH_MAX || length % 3u != 0u) {
        state->bad_length++;
    }
    state->calls++;
    state->last_length = length;
    return rgb != NULL;
}

static void pngrows_fuzz_run(const uint8_t *data, size_t size) {
    pngrows_fuzz_sink_t state = {0, 0, 0, 0};
    pngrows_info_t info = {0, 0};
    inflate_rc code = INFLATE_OK;
    pngrows_request_t request = {pngrows_fuzz_sink, &state, &code};
    pngrows_rc_t info_status = pngrows_info(data, size, &info);
    pngrows_rc_t status = pngrows_read(data, size, &pngrows_fuzz_work, &request);
    if (state.bad_order != 0u || state.bad_length != 0u) {
        abort();
    }
    if (status == PNGROWS_OK &&
        (info_status != PNGROWS_OK || info.width < 1u || info.width > PNGROWS_WIDTH_MAX ||
         info.height < 1u || info.height > PNGROWS_HEIGHT_MAX || state.calls != info.height)) {
        abort();
    }
}

static void pngrows_fuzz_seed(void) {
    pngrows_fuzz_run(pngrows_fixture_rgb_1x1, pngrows_fixture_rgb_1x1_len);
    pngrows_fuzz_run(pngrows_fixture_rgba_1x1, pngrows_fixture_rgba_1x1_len);
    pngrows_fuzz_run(pngrows_fixture_filters_3x5, pngrows_fixture_filters_3x5_len);
    pngrows_fuzz_run(pngrows_fixture_split_idat, pngrows_fixture_split_idat_len);
    pngrows_fuzz_run(pngrows_fixture_ancillary, pngrows_fixture_ancillary_len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!pngrows_fuzz_seeded) {
        pngrows_fuzz_seed();
        pngrows_fuzz_seeded = true;
    }
    pngrows_fuzz_run(data, size);
    return 0;
}
