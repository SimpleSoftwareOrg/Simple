#include "lib/fmt/pixcheck/pixcheck.h"

#include <string.h>

#include "mbedtls/sha256.h"

enum { PIXCHECK_SHA256_NOT_224 = 0, PIXCHECK_PERCENT_SCALE = 100 };

_Static_assert(sizeof(mbedtls_sha256_context) <= PIXCHECK_HASH_STATE_BYTES, "a running hash fits pixcheck_run");

static pixcheck_code pixcheck_refuse(pixcheck_run *run, pixcheck_code code) {
    run->refused = code;
    return code;
}

static bool pixcheck_frame_valid(const pixcheck_request *request) {
    return request->frame_width <= (uint32_t)PIXCHECK_FRAME_MAX &&
           request->frame_height <= (uint32_t)PIXCHECK_FRAME_MAX;
}

static bool pixcheck_rect_valid(const pixcheck_request *request) {
    const pixcheck_rect *rect = &request->rect;
    if (rect->width == 0u || rect->height == 0u) {
        return false;
    }
    if (rect->left >= request->frame_width || rect->top >= request->frame_height) {
        return false;
    }
    return rect->width <= request->frame_width - rect->left &&
           rect->height <= request->frame_height - rect->top;
}

static bool pixcheck_kind_valid(pixcheck_kind kind) {
    return kind == PIXCHECK_KIND_HASH || kind == PIXCHECK_KIND_CROP;
}

static uint64_t pixcheck_rgb_bytes(uint32_t width, uint32_t height) {
    return (uint64_t)width * (uint64_t)height * (uint64_t)PIXCHECK_RGB_CHANNELS;
}

static pixcheck_code pixcheck_crop_request_check(const pixcheck_request *request) {
    if (request->kind != PIXCHECK_KIND_CROP) {
        return PIXCHECK_OK;
    }
    if (request->tol_pct > PIXCHECK_TOL_MAX) {
        return PIXCHECK_REFUSED_TOLERANCE;
    }
    if (request->reference == NULL) {
        return PIXCHECK_REFUSED_NULL;
    }
    uint64_t expected = pixcheck_rgb_bytes(request->rect.width, request->rect.height);
    if ((uint64_t)request->reference_len != expected) {
        return PIXCHECK_REFUSED_REFERENCE;
    }
    return PIXCHECK_OK;
}

static pixcheck_code pixcheck_request_check(const pixcheck_request *request) {
    if (!pixcheck_frame_valid(request)) {
        return PIXCHECK_REFUSED_FRAME;
    }
    if (!pixcheck_rect_valid(request)) {
        return PIXCHECK_REFUSED_RECT;
    }
    if (!pixcheck_kind_valid(request->kind)) {
        return PIXCHECK_REFUSED_KIND;
    }
    return pixcheck_crop_request_check(request);
}

static void pixcheck_run_clear(pixcheck_run *run) {
    memset(run, 0, sizeof *run);
}

static void pixcheck_run_set_rect(pixcheck_run *run, const pixcheck_request *request) {
    run->frame_width = request->frame_width;
    run->frame_height = request->frame_height;
    run->rect_left = request->rect.left;
    run->rect_top = request->rect.top;
    run->rect_width = request->rect.width;
    run->rect_height = request->rect.height;
    run->last_row = request->rect.top + request->rect.height - 1u;
    run->kind = request->kind;
}

static void pixcheck_hash_load(const pixcheck_run *run, mbedtls_sha256_context *context) {
    memcpy(context, run->hash_state, sizeof *context);
}

static void pixcheck_hash_save(pixcheck_run *run, const mbedtls_sha256_context *context) {
    memset(run->hash_state, 0, sizeof run->hash_state);
    memcpy(run->hash_state, context, sizeof *context);
}

static bool pixcheck_hash_begin(pixcheck_run *run) {
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    bool started = mbedtls_sha256_starts(&context, PIXCHECK_SHA256_NOT_224) == 0;
    if (started) {
        pixcheck_hash_save(run, &context);
    }
    mbedtls_sha256_free(&context);
    return started;
}

static pixcheck_code pixcheck_run_prepare(pixcheck_run *run, const pixcheck_request *request) {
    pixcheck_run_set_rect(run, request);
    if (request->kind == PIXCHECK_KIND_CROP) {
        run->reference = request->reference;
        run->delta = request->delta;
        run->tol_pct = request->tol_pct;
        return PIXCHECK_OK;
    }
    if (!pixcheck_hash_begin(run)) {
        return pixcheck_refuse(run, PIXCHECK_REFUSED_HASH);
    }
    return PIXCHECK_OK;
}

pixcheck_code pixcheck_begin(pixcheck_run *run, const pixcheck_request *request) {
    if (run == NULL) {
        return PIXCHECK_REFUSED_NULL;
    }
    pixcheck_run_clear(run);
    if (request == NULL) {
        return pixcheck_refuse(run, PIXCHECK_REFUSED_NULL);
    }
    pixcheck_code check = pixcheck_request_check(request);
    if (check != PIXCHECK_OK) {
        return pixcheck_refuse(run, check);
    }
    return pixcheck_run_prepare(run, request);
}

static bool pixcheck_hash_update(pixcheck_run *run, const uint8_t *bytes, size_t length) {
    mbedtls_sha256_context context;
    pixcheck_hash_load(run, &context);
    bool updated = mbedtls_sha256_update(&context, bytes, length) == 0;
    if (updated) {
        pixcheck_hash_save(run, &context);
    }
    mbedtls_sha256_free(&context);
    return updated;
}

static bool pixcheck_hash_finish(pixcheck_run *run, uint8_t digest[PIXCHECK_DIGEST_BYTES]) {
    mbedtls_sha256_context context;
    pixcheck_hash_load(run, &context);
    bool finished = mbedtls_sha256_finish(&context, digest) == 0;
    mbedtls_sha256_free(&context);
    return finished;
}

static bool pixcheck_row_in_rect(const pixcheck_run *run, uint32_t row_index) {
    return row_index >= run->rect_top && row_index - run->rect_top < run->rect_height;
}

static bool pixcheck_feed_hash(pixcheck_run *run, const uint8_t *row_bytes) {
    size_t offset = (size_t)run->rect_left * (size_t)PIXCHECK_RGB_CHANNELS;
    size_t length = (size_t)run->rect_width * (size_t)PIXCHECK_RGB_CHANNELS;
    return pixcheck_hash_update(run, row_bytes + offset, length);
}

static bool pixcheck_pixel_differs(const uint8_t *row_pixel, const uint8_t *reference_pixel, uint8_t delta) {
    for (size_t channel = 0; channel < (size_t)PIXCHECK_RGB_CHANNELS; channel++) {
        uint32_t first = row_pixel[channel];
        uint32_t second = reference_pixel[channel];
        uint32_t difference = first > second ? first - second : second - first;
        if (difference > (uint32_t)delta) {
            return true;
        }
    }
    return false;
}

static void pixcheck_feed_crop(pixcheck_run *run, uint32_t row_index, const uint8_t *row_bytes) {
    size_t row_base = (size_t)run->rect_left * (size_t)PIXCHECK_RGB_CHANNELS;
    size_t reference_base = (size_t)(row_index - run->rect_top) * (size_t)run->rect_width *
                            (size_t)PIXCHECK_RGB_CHANNELS;
    for (uint32_t column = 0; column < run->rect_width; column++) {
        size_t row_at = row_base + (size_t)column * (size_t)PIXCHECK_RGB_CHANNELS;
        size_t reference_at = reference_base + (size_t)column * (size_t)PIXCHECK_RGB_CHANNELS;
        if (pixcheck_pixel_differs(row_bytes + row_at, run->reference + reference_at, run->delta)) {
            run->differing++;
        }
    }
}

static pixcheck_code pixcheck_feed_row(pixcheck_run *run, const pixcheck_row *row) {
    if (run->kind == PIXCHECK_KIND_HASH) {
        if (!pixcheck_feed_hash(run, row->bytes)) {
            return pixcheck_refuse(run, PIXCHECK_REFUSED_HASH);
        }
        return PIXCHECK_OK;
    }
    pixcheck_feed_crop(run, row->index, row->bytes);
    return PIXCHECK_OK;
}

static pixcheck_code pixcheck_feed_active(pixcheck_run *run, const pixcheck_row *row) {
    if (row == NULL || row->bytes == NULL) {
        return pixcheck_refuse(run, PIXCHECK_REFUSED_NULL);
    }
    if (run->done || row->index != run->next_row || row->index >= run->frame_height) {
        return pixcheck_refuse(run, PIXCHECK_REFUSED_ROW_ORDER);
    }
    if (pixcheck_row_in_rect(run, row->index)) {
        pixcheck_code status = pixcheck_feed_row(run, row);
        if (status != PIXCHECK_OK) {
            return status;
        }
    }
    run->next_row++;
    return PIXCHECK_OK;
}

pixcheck_code pixcheck_feed(pixcheck_run *run, const pixcheck_row *row) {
    if (run == NULL) {
        return PIXCHECK_REFUSED_NULL;
    }
    if (run->refused != PIXCHECK_OK) {
        return run->refused;
    }
    return pixcheck_feed_active(run, row);
}

static pixcheck_code pixcheck_finish_run(pixcheck_run *run) {
    if (run->kind == PIXCHECK_KIND_HASH) {
        if (!pixcheck_hash_finish(run, run->digest)) {
            return pixcheck_refuse(run, PIXCHECK_REFUSED_HASH);
        }
        return PIXCHECK_OK;
    }
    uint64_t pixels = (uint64_t)run->rect_width * (uint64_t)run->rect_height;
    uint64_t allowed = (uint64_t)run->tol_pct * pixels;
    run->match = run->differing * (uint64_t)PIXCHECK_PERCENT_SCALE <= allowed;
    return PIXCHECK_OK;
}

static void pixcheck_result_write(const pixcheck_run *run, pixcheck_result *result) {
    memset(result, 0, sizeof *result);
    if (run->kind == PIXCHECK_KIND_HASH) {
        memcpy(result->digest, run->digest, PIXCHECK_DIGEST_BYTES);
        return;
    }
    result->differing = run->differing;
    result->match = run->match;
}

static pixcheck_code pixcheck_end_active(pixcheck_run *run, pixcheck_result *result) {
    if (!run->done) {
        if (run->next_row <= run->last_row) {
            return pixcheck_refuse(run, PIXCHECK_REFUSED_ROW_EARLY);
        }
        pixcheck_code status = pixcheck_finish_run(run);
        if (status != PIXCHECK_OK) {
            return status;
        }
        run->done = true;
    }
    pixcheck_result_write(run, result);
    return PIXCHECK_OK;
}

pixcheck_code pixcheck_end(pixcheck_run *run, pixcheck_result *result) {
    if (run == NULL) {
        return PIXCHECK_REFUSED_NULL;
    }
    if (run->refused != PIXCHECK_OK) {
        return run->refused;
    }
    if (result == NULL) {
        return pixcheck_refuse(run, PIXCHECK_REFUSED_NULL);
    }
    return pixcheck_end_active(run, result);
}

bool pixcheck_digest_equal(const uint8_t *digest, const uint8_t *expected) {
    if (digest == NULL || expected == NULL) {
        return false;
    }
    uint32_t difference = 0;
    for (size_t index = 0; index < (size_t)PIXCHECK_DIGEST_BYTES; index++) {
        difference |= (uint32_t)digest[index] ^ (uint32_t)expected[index];
    }
    return difference == 0;
}
