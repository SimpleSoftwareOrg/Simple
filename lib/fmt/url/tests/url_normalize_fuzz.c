#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/url/url.h"

enum {
    URL_NORMALIZE_FUZZ_INPUT_MAX = 2048,
    URL_NORMALIZE_FUZZ_ROOM = URL_NORMALIZE_FUZZ_INPUT_MAX + 2
};

static const char *const url_normalize_fuzz_seeds[] = {
    "https://example.test/",
    "http://mirror.example",
    "plain-domain.test/",
    "EXAMPLE.test",
    ""
};

static char url_normalize_fuzz_first_storage[URL_NORMALIZE_FUZZ_ROOM];
static char url_normalize_fuzz_second_storage[URL_NORMALIZE_FUZZ_ROOM];
static bool url_normalize_fuzz_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void url_normalize_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void url_normalize_fuzz_start(core_buf_t *buffer, char *storage, size_t capacity) {
    bool ready = core_buf_init(buffer, storage, capacity);
    url_normalize_fuzz_require(ready);
}

static bool url_normalize_fuzz_equal(core_str_t left, core_str_t right) {
    if (left.len != right.len) {
        return false;
    }
    if (left.len == 0) {
        return true;
    }
    return memcmp(left.ptr, right.ptr, left.len) == 0;
}

static void url_normalize_fuzz_check_invalid(core_str_t raw) {
    core_buf_t buffer;
    url_status_t status;
    url_normalize_fuzz_start(&buffer, url_normalize_fuzz_second_storage, 0);
    status = url_base_normalize(raw, &buffer);
    url_normalize_fuzz_require(status == URL_E_INVALID);
    url_normalize_fuzz_require(!core_buf_overflow(&buffer));
    url_normalize_fuzz_require(core_buf_len(&buffer) == 0);
}

static void url_normalize_fuzz_check_idempotent(core_str_t normalized) {
    core_buf_t again;
    url_status_t status;
    core_str_t repeated;
    url_normalize_fuzz_start(&again, url_normalize_fuzz_second_storage, normalized.len + 1);
    status = url_base_normalize(normalized, &again);
    url_normalize_fuzz_require(status == URL_OK);
    url_normalize_fuzz_require(!core_buf_overflow(&again));
    repeated = core_buf_str(&again);
    url_normalize_fuzz_require(url_normalize_fuzz_equal(repeated, normalized));
}

static void url_normalize_fuzz_check_fit(core_str_t raw, core_str_t normalized) {
    core_buf_t buffer;
    url_status_t status;
    core_str_t fitted;
    url_normalize_fuzz_start(&buffer, url_normalize_fuzz_second_storage, normalized.len + 1);
    status = url_base_normalize(raw, &buffer);
    url_normalize_fuzz_require(status == URL_OK);
    url_normalize_fuzz_require(!core_buf_overflow(&buffer));
    fitted = core_buf_str(&buffer);
    url_normalize_fuzz_require(url_normalize_fuzz_equal(fitted, normalized));
}

static void url_normalize_fuzz_check_short(core_str_t raw, core_str_t normalized) {
    core_buf_t buffer;
    url_status_t status;
    url_normalize_fuzz_start(&buffer, url_normalize_fuzz_second_storage, normalized.len);
    status = url_base_normalize(raw, &buffer);
    url_normalize_fuzz_require(status == URL_E_OVERFLOW);
    url_normalize_fuzz_require(core_buf_overflow(&buffer));
    url_normalize_fuzz_require(core_buf_len(&buffer) == 0);
    url_normalize_fuzz_start(&buffer, url_normalize_fuzz_second_storage, 0);
    status = url_base_normalize(raw, &buffer);
    url_normalize_fuzz_require(status == URL_E_OVERFLOW);
    url_normalize_fuzz_require(core_buf_overflow(&buffer));
    url_normalize_fuzz_require(core_buf_len(&buffer) == 0);
}

static void url_normalize_fuzz_check_valid(core_str_t raw, core_str_t normalized) {
    url_normalize_fuzz_require(normalized.len >= 1);
    url_normalize_fuzz_require(url_base_is_valid(normalized));
    url_normalize_fuzz_check_idempotent(normalized);
    url_normalize_fuzz_check_fit(raw, normalized);
    url_normalize_fuzz_check_short(raw, normalized);
}

static void url_normalize_fuzz_check(core_str_t raw) {
    core_buf_t buffer;
    url_status_t status;
    core_str_t normalized;
    url_normalize_fuzz_start(&buffer, url_normalize_fuzz_first_storage, raw.len + 1);
    status = url_base_normalize(raw, &buffer);
    url_normalize_fuzz_require(status == URL_OK || status == URL_E_INVALID);
    if (status == URL_E_INVALID) {
        url_normalize_fuzz_require(!core_buf_overflow(&buffer));
        url_normalize_fuzz_require(core_buf_len(&buffer) == 0);
        url_normalize_fuzz_check_invalid(raw);
        return;
    }
    url_normalize_fuzz_require(!core_buf_overflow(&buffer));
    normalized = core_buf_str(&buffer);
    url_normalize_fuzz_check_valid(raw, normalized);
}

static void url_normalize_fuzz_check_seeds(void) {
    size_t index;
    for (index = 0; index < sizeof url_normalize_fuzz_seeds / sizeof url_normalize_fuzz_seeds[0]; index++) {
        core_str_t seed = core_str_from_cstr(url_normalize_fuzz_seeds[index]);
        url_normalize_fuzz_check(seed);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw;
    if (!url_normalize_fuzz_seeded) {
        url_normalize_fuzz_check_seeds();
        url_normalize_fuzz_seeded = true;
    }
    url_normalize_fuzz_require(data != NULL || size == 0);
    raw.ptr = (const char *)data;
    raw.len = size < URL_NORMALIZE_FUZZ_INPUT_MAX ? size : URL_NORMALIZE_FUZZ_INPUT_MAX;
    url_normalize_fuzz_check(raw);
    return 0;
}
