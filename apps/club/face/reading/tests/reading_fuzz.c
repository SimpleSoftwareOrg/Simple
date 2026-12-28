#include "apps/club/face/reading/reading.h"

#include <stddef.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { READING_FUZZ_BYTES = 65488 };

static unsigned char reading_fuzz_out[READING_FUZZ_BYTES];

static void reading_fuzz_run_list(rows *builder, const void *subject) {
    reading_fill(builder, subject, false);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rows_data src;
    uint32_t bytes = 0;
    uint32_t len = size > READING_FUZZ_BYTES ? READING_FUZZ_BYTES : (uint32_t)size;
    if (!rows_data_open(&src, data, len, &knowhow_keep_page_table)) return 0;
    rows_reply list_reply = {.fill = reading_fuzz_run_list, .subject = &src};
    (void)rows_collect(&list_reply, reading_fuzz_out, sizeof reading_fuzz_out, &bytes);
    return 0;
}
