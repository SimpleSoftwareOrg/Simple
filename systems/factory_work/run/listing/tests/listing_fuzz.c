#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/listing/listing.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static listing_list first;
static listing_list again;

static void require(bool holds) {
    if (!holds) abort();
}

static bool text_ok(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t step = json_utf8_seq_len(bytes + place, text.len - place);
        if (step == 0u) return false;
        if (json_utf8_hidden(bytes + place, step) && !json_utf8_in_emoji(bytes, text.len, place)) return false;
        place += step;
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {.ptr = first.text, .len = 0};
    listing_row row;
    uint32_t rows = 0;
    listing_read(data, size, &first);
    text.len = first.text_bytes;
    require(first.count <= LISTING_ROWS_MAX && first.text_bytes <= LISTING_ROWS_MAX * LISTING_ROW_MAX);
    require(text_ok(text));
    for (size_t place = listing_next(text, 0, &row); place > 0u; place = listing_next(text, place, &row)) {
        require(row.number > 0u && row.number <= LISTING_NUMBER_MAX);
        require(row.title.len > 0u && row.title.len <= LISTING_TITLE_MAX);
        rows++;
    }
    require(rows == first.count);
    listing_read((const unsigned char *)first.text, first.text_bytes, &again);
    require(again.count == first.count && again.text_bytes == first.text_bytes);
    return 0;
}
