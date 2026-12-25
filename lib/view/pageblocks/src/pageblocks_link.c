#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { LINK_WORD_BITS = 64, LINK_PLAIN_PARTS = 64 };

static bool link_one_value(const char *pattern) {
    uint32_t count = 0;
    for (const char *letter = pattern; *letter != '\0'; letter++) count += *letter == '{' ? 1 : 0;
    return count == 1;
}

static uint32_t link_page_of(const pageblocks_rules *rules, core_str_t thing) {
    uint32_t index = 0;
    for (; index < rules->address_count; index++) {
        const pageaddress_row *row = &rules->addresses[index];
        if (row->thing != NULL && core_str_eq(core_str_from_cstr(row->thing), thing) && link_one_value(row->pattern)) break;
    }
    return index;
}

static bool link_page_open(pageblocks *look, uint32_t page) {
    const pageblocks_asks *asks = &look->own.asks;
    if (page >= asks->rules->address_count || page >= PAGEADDRESS_ROWS_MAX || asks->leads == NULL) return false;
    uint32_t word = page / LINK_WORD_BITS;
    uint64_t bit = UINT64_C(1) << (page % LINK_WORD_BITS);
    if ((look->pages_asked[word] & bit) == 0) {
        look->pages_asked[word] |= bit;
        if (asks->leads(asks->context, &look->own.ask, &asks->rules->addresses[page])) look->pages_open[word] |= bit;
    }
    return (look->pages_open[word] & bit) != 0;
}

bool pageblocks_link_open(pageblocks *look, const rows_field *column) {
    if ((look->classes_left_out >> column->class & 1) != 0) return false;
    return link_page_open(look, link_page_of(look->own.asks.rules, core_str_from_cstr(column->thing)));
}

core_str_t pageblocks_link_led(void *context, core_str_t link) {
    pageblocks *look = context;
    const pageblocks_rules *rules = look->own.asks.rules;
    core_str_t thing = {0};
    core_buf_t out;
    pageaddress target = {.path_count = 1};
    if (!core_str_split_once(link, core_str_from_cstr(":"), &thing, &target.path[0])) return (core_str_t){0};
    uint32_t page = link_page_of(rules, thing);
    if (!link_page_open(look, page) || !core_buf_init(&out, look->words, sizeof look->words)) return (core_str_t){0};
    target.row = &rules->addresses[page];
    if (!pageaddress_write(rules->addresses, rules->address_count, &target, &out)) return (core_str_t){0};
    return core_buf_str(&out);
}

static const rows_field *link_column(const pageblocks_bound *bound, const screendoc_part *part) {
    const json_value_t *action = json_obj_get(part->value, core_str_from_cstr("action"));
    const json_value_t *context = json_obj_get(json_obj_get(action, core_str_from_cstr("event")), core_str_from_cstr("context"));
    core_str_t path = {0};
    if (!json_get_str(json_obj_get(json_obj_get(context, core_str_from_cstr("to")), core_str_from_cstr("@path")), &path)) return NULL;
    const rows_field *column = rows_table_column(pageblocks_table(bound, part->source), part->shape, path);
    return column != NULL && column->kind == ROWS_COLUMN_LINK ? column : NULL;
}

uint64_t pageblocks_link_plain(pageblocks *look, const pageblocks_bound *bound, const screendoc *doc) {
    uint64_t plain = 0;
    for (uint32_t index = 0; index < doc->part_count && index < LINK_PLAIN_PARTS; index++) {
        const screendoc_part *part = &doc->parts[index];
        const rows_field *column = part->source < doc->source_count ? link_column(bound, part) : NULL;
        if (column != NULL && !pageblocks_link_open(look, column)) plain |= UINT64_C(1) << index;
    }
    return plain;
}
