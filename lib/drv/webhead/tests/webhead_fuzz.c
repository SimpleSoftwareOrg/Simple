#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_FUZZ_ROOM = 2 * WEBHEAD_BYTES_MAX, WEBHEAD_FUZZ_LENGTH_MAX = 4096 };

static unsigned char fuzzed[WEBHEAD_FUZZ_ROOM];
static unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
static edgetoken_result_t result;
static webhead_fields fields;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void webhead_require(bool holds) {
    if (!holds) abort();
}

static void webhead_fuzz_rules(void) {
    webhead_reading asked = {.page_itself = false, .site_optional = false};
    bool reading = webhead_reading_ok(&fields, core_str_from_cstr(mediakit_origin), &asked);
    size_t length = 0;
    uint16_t status = webhead_length(fields.field[WEBHEAD_FIELD_LENGTH].value, WEBHEAD_FUZZ_LENGTH_MAX, &length);
    webhead_require(status == 0 || status == 400 || status == 413);
    webhead_require(length <= WEBHEAD_FUZZ_LENGTH_MAX);
    if (webhead_writing_ok(&fields, core_str_from_cstr(mediakit_origin))) webhead_require(reading);
    webhead_require(webhead_fields_single(&fields, false) <= webhead_fields_single(&fields, true));
}

static void webhead_fuzz_token(void) {
    char email[EDGETOKEN_EMAIL_BYTES];
    uint16_t email_len = 0;
    webhead_signer signer = {.keys = mediakit_keys(), .config = &mediakit_site()->token, .now_utc = MEDIAKIT_NOW, .scratch = scratch,
                             .scratch_cap = sizeof scratch, .result = &result};
    uint16_t status = webhead_token_check(&signer, &fields, email, &email_len);
    webhead_require(status == 0 || status == 401 || status == 403);
    webhead_require(email_len < EDGETOKEN_EMAIL_BYTES && result.email_len == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len = size < sizeof fuzzed ? size : sizeof fuzzed;
    size_t end = 0;
    if (len == 0) return 0;
    memcpy(fuzzed, data, len);
    if (webhead_end(fuzzed, len, &end) != WEBHEAD_END_FOUND) return 0;
    webhead_require(end <= len && end <= WEBHEAD_BYTES_MAX);
    if (webhead_scan(fuzzed, end, &fields) != 0) return 0;
    webhead_fuzz_rules();
    webhead_fuzz_token();
    return 0;
}
