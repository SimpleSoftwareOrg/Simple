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

static void webhead_fuzz_length(void) {
    size_t length = 0;
    uint16_t status = webhead_length_check(&fields, WEBHEAD_FUZZ_LENGTH_MAX, true, &length);
    webhead_require(status == 0 || status == 400 || status == 413);
    webhead_require(length <= WEBHEAD_FUZZ_LENGTH_MAX && (status == 0 || length == 0));
    webhead_require(webhead_single_check(&fields, true) <= webhead_single_check(&fields, false));
}

static void webhead_fuzz_person(bool reading) {
    webhead_site site = {.origin = core_str_from_cstr(mediakit_origin), .token = mediakit_site()->token};
    webhead_signer signer = {.site = &site, .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW, .scratch = scratch,
                             .scratch_cap = sizeof scratch, .result = &result};
    webhead_asked asked = {.reading = reading, .page_itself = false, .site_optional = false};
    char email[EDGETOKEN_EMAIL_BYTES];
    webhead_person person = {.email = email, .email_cap = sizeof email, .email_len = 0};
    uint16_t status = webhead_person_check(&fields, &signer, &asked, &person);
    webhead_require(status == 0 || status == 401 || status == 403);
    webhead_require(person.email_len < sizeof email && email[person.email_len] == '\0');
    webhead_require(status == 0 || person.email_len == 0);
    webhead_require(status != 0 || fields.field[WEBHEAD_FIELD_FETCH_SITE].count == 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len = size < sizeof fuzzed ? size : sizeof fuzzed;
    size_t end = 0;
    if (len == 0) return 0;
    memcpy(fuzzed, data, len);
    if (webhead_end(fuzzed, len, &end) != WEBHEAD_END_FOUND) return 0;
    webhead_require(end <= len && end <= WEBHEAD_BYTES_MAX);
    if (webhead_scan(fuzzed, end, &fields) != 0) return 0;
    webhead_fuzz_length();
    webhead_fuzz_person(false);
    webhead_fuzz_person(true);
    return 0;
}
