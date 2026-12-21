#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

void d1_parse_brands_from(const d1_brands_set *event, ev_bytes rows, d1_parse_brands *brands) {
    uint32_t held = rows.bytes == NULL ? 0u : rows.len / D1_BRAND_ROW_BYTES;
    uint8_t count = event->count < D1_BRANDS_MAX ? event->count : D1_BRANDS_MAX;
    memset(brands, 0, sizeof *brands);
    while (count > held) count--;
    if (count > 0) memcpy(brands->brand, rows.bytes, (size_t)count * sizeof(d1_brand_row));
    brands->count = count;
}

void d1_parse_brands_on_brands_set(d1_parse_brands *state, const ev_head *head, const d1_brands_set *event, ev_bytes tail) {
    (void)head;
    d1_parse_brands_from(event, tail, state);
}

void d1_parse_image_base_from(const d1_image_base_set *event, ev_bytes tail, d1_content_base *base) {
    d1_content_base_from(event, tail, base);
}

void d1_parse_image_base_on_set(d1_content_base *state, const ev_head *head, const d1_image_base_set *event, ev_bytes tail) {
    (void)head;
    d1_parse_image_base_from(event, tail, state);
}
