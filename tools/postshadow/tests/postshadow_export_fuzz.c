#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "tools/postshadow/postshadow.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static postshadow_export fuzz_export;

static void postshadow_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool postshadow_fuzz_drop_line(void *context, core_str_t line) {
    (void)context;
    (void)line;
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    postshadow_sink sink = {NULL, postshadow_fuzz_drop_line};
    bool parsed = postshadow_export_parse(&fuzz_export, data, size, sink);
    postshadow_fuzz_require(fuzz_export.count <= 4096u);
    if (parsed) {
        postshadow_fuzz_require(fuzz_export.bad_lines == 0u);
        postshadow_fuzz_require(!fuzz_export.overflow);
    }
    if (fuzz_export.count > 0u) {
        postshadow_fuzz_require(fuzz_export.min_published_utc <= fuzz_export.max_published_utc);
    }
    for (uint32_t index = 0; index < fuzz_export.count; index++) {
        const postshadow_export_record *rec = &fuzz_export.records[index];
        bool any_nonzero = false;
        postshadow_fuzz_require(rec->channel >= 1u && rec->channel <= 16u);
        postshadow_fuzz_require(rec->text_bytes <= 8192u);
        postshadow_fuzz_require(rec->image_count <= 4u);
        postshadow_fuzz_require(rec->is_weekly <= 1u);
        for (size_t pos = 0; pos < EDITORIAL_ID_BYTES; pos++) {
            if (rec->event_id[pos] != 0) any_nonzero = true;
        }
        postshadow_fuzz_require(rec->is_weekly != 0 ? !any_nonzero : any_nonzero);
    }
    return 0;
}
