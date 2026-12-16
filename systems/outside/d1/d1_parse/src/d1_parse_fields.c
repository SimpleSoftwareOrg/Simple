#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

static bool put_brand(d1_parse_walker *walker, const d1_brand_row *brand) {
    calendar_put_brand put;
    char tail[D1_BRAND_NAME_MAX + D1_BRAND_URL_MAX];
    memset(&put, 0, sizeof put);
    put.brand = brand->brand;
    put.name_bytes = brand->name_bytes;
    put.url_bytes = brand->url_bytes;
    memcpy(tail, brand->name, brand->name_bytes);
    memcpy(tail + brand->name_bytes, brand->url, brand->url_bytes);
    return d1_parse_issue(walker, D1_PARSE_PUT_BRAND, &put, (core_str_t){tail, (size_t)put.name_bytes + put.url_bytes});
}

bool d1_parse_put_brands(d1_parse_walker *walker) {
    const d1_parse_brands *brands = walker->slice.brands;
    size_t count = brands->count < D1_BRANDS_MAX ? brands->count : D1_BRANDS_MAX;
    d1_arg_page page;
    memcpy(&page, walker->arg, sizeof page);
    if (walker->operation != D1_OP_EVENTS || page.page != 0) return true;
    for (size_t index = 0; index < count; index++) {
        if (d1_row_brand_usable(&brands->brand[index]) && !put_brand(walker, &brands->brand[index])) return false;
    }
    return true;
}
