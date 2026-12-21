#include <string.h>

#include "lib/drv/framecheck/src/framecheck_internal.h"

static bool framecheck_zero_bytes(const uint8_t *bytes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) {
            return false;
        }
    }
    return true;
}

static bool framecheck_request_valid(const framecheck_wanted *wanted) {
    if (wanted->kind != FRAMECHECK_KIND_HASH && wanted->kind != FRAMECHECK_KIND_CROP) {
        return false;
    }
    if (wanted->tol_pct > FRAMECHECK_TOL_MAX) {
        return false;
    }
    return framecheck_zero_bytes(wanted->reserved, sizeof wanted->reserved);
}

static bool framecheck_rect_valid(const framecheck_wanted *wanted, const pngrows_info_t *info) {
    if (wanted->width == 0u || wanted->height == 0u) {
        return false;
    }
    if (wanted->left >= info->width || wanted->top >= info->height) {
        return false;
    }
    if (wanted->width > info->width - wanted->left) {
        return false;
    }
    return wanted->height <= info->height - wanted->top;
}

static bool framecheck_reference_valid(const framecheck_wanted *wanted, uint32_t reference_len) {
    uint64_t expected = (uint64_t)wanted->width * (uint64_t)wanted->height *
                        (uint64_t)PIXCHECK_RGB_CHANNELS;
    return (uint64_t)reference_len == expected;
}

static uint8_t framecheck_load_reference(framecheck *driver, framecheck_work *work) {
    uint32_t reference_len = 0u;
    work->reference = driver->config.blob(driver->config.blob_context, work->wanted->ref_hash,
                                          &reference_len);
    if (work->reference == NULL) {
        return FRAMECHECK_REF_MISSING;
    }
    work->reference_len = reference_len;
    if (!framecheck_reference_valid(work->wanted, reference_len)) {
        return FRAMECHECK_REF_BAD;
    }
    return FRAMECHECK_STEP_OK;
}

static uint8_t framecheck_load_inputs(framecheck *driver, framecheck_work *work) {
    uint32_t frame_len = 0u;
    work->frame = driver->config.blob(driver->config.blob_context, work->wanted->frame_hash,
                                      &frame_len);
    if (work->frame == NULL) {
        return FRAMECHECK_FRAME_MISSING;
    }
    work->frame_len = frame_len;
    if (pngrows_info(work->frame, frame_len, &work->info) != PNGROWS_OK) {
        return FRAMECHECK_FRAME_BAD;
    }
    if (!framecheck_rect_valid(work->wanted, &work->info)) {
        return FRAMECHECK_FRAME_BAD;
    }
    if (work->wanted->kind == FRAMECHECK_KIND_CROP) {
        return framecheck_load_reference(driver, work);
    }
    return FRAMECHECK_STEP_OK;
}

static bool framecheck_row_sink(void *context, uint32_t row, const uint8_t *rgb, size_t length) {
    pixcheck_run *run = context;
    (void)length;
    if (run == NULL || rgb == NULL) {
        return false;
    }
    pixcheck_row feed = {.index = row, .bytes = rgb};
    return pixcheck_feed(run, &feed) == PIXCHECK_OK;
}

static void framecheck_build_request(const framecheck_work *work, pixcheck_request *request) {
    const framecheck_wanted *wanted = work->wanted;
    *request = (pixcheck_request){
        .frame_width = work->info.width,
        .frame_height = work->info.height,
        .rect = {.left = wanted->left, .top = wanted->top, .width = wanted->width,
                 .height = wanted->height},
        .kind = wanted->kind == FRAMECHECK_KIND_HASH ? PIXCHECK_KIND_HASH : PIXCHECK_KIND_CROP,
        .reference = work->reference,
        .reference_len = work->reference_len,
        .delta = wanted->delta,
        .tol_pct = wanted->tol_pct,
    };
}

static uint8_t framecheck_map_pixcheck(pixcheck_code code) {
    if (code == PIXCHECK_REFUSED_REFERENCE) {
        return FRAMECHECK_REF_BAD;
    }
    if (code == PIXCHECK_REFUSED_TOLERANCE || code == PIXCHECK_REFUSED_KIND) {
        return FRAMECHECK_REQUEST_BAD;
    }
    return FRAMECHECK_FRAME_BAD;
}

static uint8_t framecheck_run_pixels(framecheck *driver, const framecheck_work *work,
                                     pixcheck_result *result) {
    pixcheck_request request;
    framecheck_build_request(work, &request);
    pixcheck_code begin = pixcheck_begin(&driver->check, &request);
    if (begin != PIXCHECK_OK) {
        return framecheck_map_pixcheck(begin);
    }
    inflate_rc inflate_code = INFLATE_OK;
    pngrows_request_t read_request = {.sink = framecheck_row_sink, .context = &driver->check,
                                      .inflate_code = &inflate_code};
    if (pngrows_read(work->frame, work->frame_len, &driver->work, &read_request) != PNGROWS_OK) {
        return FRAMECHECK_FRAME_BAD;
    }
    pixcheck_code finish = pixcheck_end(&driver->check, result);
    if (finish != PIXCHECK_OK) {
        return framecheck_map_pixcheck(finish);
    }
    return FRAMECHECK_STEP_OK;
}

void framecheck_failure(framecheck_done *done, uint64_t request_num, uint8_t outcome) {
    memset(done, 0, sizeof *done);
    done->request_num = request_num;
    done->outcome = outcome;
}

static uint32_t framecheck_saturate_u32(uint64_t value) {
    uint32_t result = 0u;
    if (value >= UINT32_MAX) {
        return UINT32_MAX;
    }
    for (uint32_t bit = 0x80000000u; bit != 0u; bit >>= 1) {
        if (value >= (uint64_t)bit) {
            value -= bit;
            result |= bit;
        }
    }
    return result;
}

static void framecheck_fill_result(const framecheck_wanted *wanted, const pixcheck_result *result,
                                   framecheck_done *done) {
    memset(done, 0, sizeof *done);
    done->request_num = wanted->request_num;
    if (wanted->kind == FRAMECHECK_KIND_HASH) {
        done->outcome = pixcheck_digest_equal(result->digest, wanted->ref_hash) ?
                        FRAMECHECK_MATCH : FRAMECHECK_NO_MATCH;
        memcpy(done->digest, result->digest, FRAMECHECK_HASH_BYTES);
        return;
    }
    done->outcome = result->match ? FRAMECHECK_MATCH : FRAMECHECK_NO_MATCH;
    done->differing = framecheck_saturate_u32(result->differing);
}

static void framecheck_execute_stage(framecheck *driver, framecheck_work *work,
                                     framecheck_done *done) {
    pixcheck_result result;
    memset(&result, 0, sizeof result);
    uint8_t stage = framecheck_run_pixels(driver, work, &result);
    if (stage != FRAMECHECK_STEP_OK) {
        framecheck_failure(done, work->wanted->request_num, stage);
        return;
    }
    framecheck_fill_result(work->wanted, &result, done);
}

void framecheck_execute(framecheck *driver, const framecheck_wanted *wanted, framecheck_done *done) {
    framecheck_work work;
    memset(&work, 0, sizeof work);
    work.wanted = wanted;
    if (!framecheck_request_valid(wanted)) {
        framecheck_failure(done, wanted->request_num, FRAMECHECK_REQUEST_BAD);
        return;
    }
    uint8_t stage = framecheck_load_inputs(driver, &work);
    if (stage != FRAMECHECK_STEP_OK) {
        framecheck_failure(done, wanted->request_num, stage);
        return;
    }
    framecheck_execute_stage(driver, &work, done);
}
