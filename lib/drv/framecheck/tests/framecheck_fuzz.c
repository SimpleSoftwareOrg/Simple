#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/framecheck/fixture_rgb_1x1.h"
#include "lib/drv/framecheck/tests/kit.h"

enum { FRAMECHECK_FUZZ_RGB_BYTES = 3 };

typedef struct framecheck_fuzz_hashes {
    unsigned char frame[FRAMECHECK_HASH_BYTES];
    unsigned char ref[FRAMECHECK_HASH_BYTES];
} framecheck_fuzz_hashes;

static const uint8_t framecheck_fuzz_rgb[FRAMECHECK_FUZZ_RGB_BYTES] = {0x12u, 0x34u, 0x56u};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void framecheck_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t framecheck_fuzz_byte(const uint8_t *data, size_t size, size_t position) {
    return position < size ? data[position] : 0u;
}

static bool framecheck_fuzz_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) {
            return false;
        }
    }
    return true;
}

static void framecheck_fuzz_check_done(uint32_t index, uint64_t request_num) {
    const kit_panel_state *state = framecheck_kit_state();
    framecheck_done done;
    framecheck_fuzz_require(index < state->count);
    framecheck_fuzz_require(state->events[index].kind == KIT_IN_DONE);
    framecheck_fuzz_require(state->events[index].len == FRAMECHECK_DONE_BYTES);
    memcpy(&done, state->events[index].payload, sizeof done);
    framecheck_fuzz_require(done.request_num == request_num);
    framecheck_fuzz_require(done.outcome >= FRAMECHECK_MATCH);
    framecheck_fuzz_require(done.outcome <= FRAMECHECK_REQUEST_BAD);
    framecheck_fuzz_require(framecheck_fuzz_all_zero(done.reserved, sizeof done.reserved));
}

static void framecheck_fuzz_check_grafted(uint32_t index, const framecheck_wanted *wanted,
                                          const framecheck_fuzz_hashes *hashes) {
    const kit_panel_state *state = framecheck_kit_state();
    framecheck_done done;
    framecheck_fuzz_require(index < state->count);
    memcpy(&done, state->events[index].payload, sizeof done);
    if (done.outcome < FRAMECHECK_MATCH || done.outcome > FRAMECHECK_NO_MATCH) {
        framecheck_fuzz_require(done.differing == 0u);
        framecheck_fuzz_require(framecheck_fuzz_all_zero(done.digest, sizeof done.digest));
        return;
    }
    if (wanted->kind == FRAMECHECK_KIND_HASH) {
        framecheck_fuzz_require(done.differing == 0u);
        framecheck_fuzz_require(done.outcome == FRAMECHECK_MATCH);
        framecheck_fuzz_require(memcmp(done.digest, hashes->ref, FRAMECHECK_HASH_BYTES) == 0);
        return;
    }
    framecheck_fuzz_require(done.differing <= 1u);
    framecheck_fuzz_require(framecheck_fuzz_all_zero(done.digest, sizeof done.digest));
}

static void framecheck_fuzz_fill_grafted(const uint8_t *data, size_t size,
                                         const framecheck_fuzz_hashes *hashes,
                                         framecheck_wanted *wanted) {
    size_t copy = size < sizeof *wanted ? size : sizeof *wanted;
    memset(wanted, 0, sizeof *wanted);
    if (copy > 0u) {
        memcpy(wanted, data, copy);
    }
    memcpy(wanted->frame_hash, hashes->frame, FRAMECHECK_HASH_BYTES);
    memcpy(wanted->ref_hash, hashes->ref, FRAMECHECK_HASH_BYTES);
    memset(wanted->reserved, 0, sizeof wanted->reserved);
    wanted->kind = (framecheck_fuzz_byte(data, size, 0u) & 1u) != 0u ?
                   FRAMECHECK_KIND_CROP : FRAMECHECK_KIND_HASH;
    wanted->left = framecheck_fuzz_byte(data, size, 1u) % 2u;
    wanted->top = framecheck_fuzz_byte(data, size, 2u) % 2u;
    wanted->width = framecheck_fuzz_byte(data, size, 3u) % 3u;
    wanted->height = framecheck_fuzz_byte(data, size, 4u) % 3u;
    wanted->tol_pct = framecheck_fuzz_byte(data, size, 5u) % 102u;
    wanted->delta = framecheck_fuzz_byte(data, size, 6u);
}

static bool framecheck_fuzz_prepare(framecheck_fuzz_hashes *hashes) {
    framecheck_kit_reset();
    if (!framecheck_kit_start()) {
        return false;
    }
    if (!framecheck_kit_store_bytes(framecheck_fixture_rgb_1x1, framecheck_fixture_rgb_1x1_len,
                                    hashes->frame)) {
        return false;
    }
    return framecheck_kit_store_bytes(framecheck_fuzz_rgb, FRAMECHECK_FUZZ_RGB_BYTES, hashes->ref);
}

static uint64_t framecheck_fuzz_request_num(const uint8_t *data, size_t size) {
    uint64_t request_num = 0u;
    if (size >= sizeof request_num) {
        memcpy(&request_num, data, sizeof request_num);
    }
    return request_num;
}

static void framecheck_fuzz_raw(const uint8_t *data, uint32_t raw_len,
                                const framecheck_wanted *grafted) {
    framecheck_fuzz_require(framecheck_kit_deliver_raw(KIT_OUT_WANTED, data, raw_len, false));
    framecheck_fuzz_require(framecheck_kit_run());
    framecheck_fuzz_require(framecheck_kit_state()->count == 1u);
    framecheck_fuzz_check_done(0u, framecheck_fuzz_request_num(data, raw_len));
    framecheck_fuzz_require(framecheck_kit_deliver_raw(KIT_OUT_WANTED, grafted,
                                                       (uint32_t)sizeof *grafted, false));
    framecheck_fuzz_require(framecheck_kit_run());
    framecheck_fuzz_require(framecheck_kit_state()->count == 2u);
    framecheck_fuzz_check_done(1u, grafted->request_num);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    framecheck_fuzz_hashes hashes;
    framecheck_wanted grafted;
    uint32_t raw_len;
    if (size > UINT32_MAX) {
        return 0;
    }
    raw_len = (uint32_t)size;
    framecheck_fuzz_require(framecheck_fuzz_prepare(&hashes));
    framecheck_fuzz_fill_grafted(data, size, &hashes, &grafted);
    framecheck_fuzz_raw(data, raw_len, &grafted);
    framecheck_fuzz_check_grafted(1u, &grafted, &hashes);
    return 0;
}
