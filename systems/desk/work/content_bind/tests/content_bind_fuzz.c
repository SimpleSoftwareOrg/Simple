#include <stdint.h>
#include <string.h>

#include "systems/desk/work/content_bind/content_bind.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char fuzz_scratch[CBIND_JPULL_SCRATCH];
static cbind_text_parsed fuzz_parsed;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t events = 0u;
    uint32_t bad = 0u;
    uint16_t key_code = 0u;
    uint8_t pressed = 0u;
    uint32_t clamped = size > WORK_CONTENT_TEXT_MAX ? WORK_CONTENT_TEXT_MAX : (uint32_t)size;
    core_str_t input = {(const char *)data, clamped};
    if (data == NULL) return 0;
    (void)cbind_check_text(input, &events, &bad);
    (void)cbind_parse_text_blob(input, fuzz_scratch, sizeof fuzz_scratch, &fuzz_parsed);
    (void)cbind_media_dir_ok(input);
    if (clamped >= 2u) {
        cbind_key_query query = {data, clamped, data[0], fuzz_scratch, sizeof fuzz_scratch};
        (void)cbind_blob_key_at(&query, &key_code, &pressed);
    }
    return 0;
}
