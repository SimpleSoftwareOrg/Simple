#include "lib/base/core/parse.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { PLACE_NUMBERS = 4 };
enum { LINK_WORD_BITS = 64, LINK_PLAIN_PARTS = 64 };

static bool place_part(core_str_t *rest, const char *mark, core_str_t *part) {
    core_str_t after = {0};
    bool more = core_str_split_once(*rest, core_str_from_cstr(mark), part, &after);
    *rest = after;
    return part->len > 0 && (!more || after.len > 0);
}

static bool place_number(core_str_t *rest, uint64_t *number) {
    core_str_t part = {0};
    return place_part(rest, ".", &part) && core_parse_u64(part, number);
}

static bool place_weight(core_str_t rest, screenframe_held *held) {
    uint64_t numbers[PLACE_NUMBERS] = {[PLACE_NUMBERS - 1] = SCREENFRAME_ROOM_KEPT};
    for (uint32_t index = 0; index < PLACE_NUMBERS; index++) {
        if (rest.len == 0 && index == PLACE_NUMBERS - 1) break;
        if (!place_number(&rest, &numbers[index])) return false;
    }
    *held = (screenframe_held){.components = numbers[0], .values = numbers[1], .bytes = numbers[2], .kept = numbers[3]};
    return rest.len == 0;
}

static bool place_entry(core_str_t entry, blockpage_page *page) {
    core_str_t rest = entry;
    uint32_t index = page->surface_count;
    if (index == BLOCKPAGE_SURFACES || !place_part(&rest, ".", &page->surfaces[index])) return false;
    if (!place_part(&rest, ".", &page->stamp) || page->stamp.len != BLOCKPAGE_STAMP) return false;
    page->surface_count++;
    return place_weight(rest, &page->held[index]);
}

static bool place_entries(core_str_t holds, blockpage_page *page) {
    core_str_t rest = holds;
    char bytes[BLOCKPAGE_KEY];
    core_buf_t name;
    while (rest.len > 0) {
        core_str_t entry = {0};
        if (!place_part(&rest, ",", &entry) || !place_entry(entry, page)) return false;
    }
    return core_buf_init(&name, bytes, sizeof bytes) && screenframe_surface_next(&name, page->surfaces, page->surface_count);
}

static bool place_same(const pageaddress *one, const pageaddress *other) {
    if (one->row != other->row || one->path_count != other->path_count) return false;
    for (uint32_t index = 0; index < one->path_count; index++) {
        if (!core_str_eq(one->path[index], other->path[index])) return false;
    }
    return true;
}

static uint32_t place_values(const char *pattern) {
    uint32_t count = 0;
    for (const char *letter = pattern; *letter != '\0'; letter++) count += *letter == '{' ? 1 : 0;
    return count;
}

static bool place_parent(const pageblocks_rules *rules, const pageaddress *address, pageaddress *parent) {
    if (address->row->parent == NULL) return false;
    *parent = (pageaddress){0};
    for (uint32_t index = 0; index < rules->address_count; index++) {
        const pageaddress_row *row = &rules->addresses[index];
        if (!core_str_eq(core_str_from_cstr(row->name), core_str_from_cstr(address->row->parent))) continue;
        uint32_t values = place_values(row->pattern);
        if (values > address->path_count) return false;
        parent->row = row;
        parent->path_count = values & UINT8_MAX;
        for (uint32_t place = 0; place < values; place++) parent->path[place] = address->path[place];
        return true;
    }
    return false;
}

static uint32_t place_parent_among(const pageblocks *look, const pageaddress *shown, uint32_t top) {
    pageaddress parent;
    pageaddress below;
    if (!place_parent(look->own.asks.rules, &look->address, &parent)) return 0;
    if (place_same(&parent, shown)) return top;
    bool two = top == BLOCKPAGE_SURFACES && place_parent(look->own.asks.rules, shown, &below);
    return two && place_same(&parent, &below) ? 1 : 0;
}

void pageblocks_place(const pageblocks *look, blockpage_page *page) {
    pageaddress shown;
    const pageblocks_rules *rules = look->own.asks.rules;
    page->surface_count = 0;
    page->stamp = (core_str_t){0};
    page->same = 0;
    page->parent = 0;
    if (!place_entries(look->own.ask.holds, page)) {
        page->surface_count = 0;
        page->stamp = (core_str_t){0};
    }
    if (page->surface_count == 0 || !look->found) return;
    if (!pageaddress_read(rules->addresses, rules->address_count, look->own.ask.from, &shown)) return;
    if (place_same(&look->address, &shown)) page->same = page->surface_count;
    page->parent = place_parent_among(look, &shown, page->surface_count);
}

static bool link_row_is(const pageaddress_row *row, core_str_t thing) {
    core_str_t whole = core_str_from_cstr("page_");
    if (!core_str_starts_with(thing, whole)) {
        return row->thing != NULL && core_str_eq(core_str_from_cstr(row->thing), thing) && place_values(row->pattern) == 1;
    }
    core_str_t name = {.ptr = thing.ptr + whole.len, .len = thing.len - whole.len};
    return core_str_eq(core_str_from_cstr(row->name), name) && place_values(row->pattern) == 0;
}

static uint32_t link_page_of(const pageblocks_rules *rules, core_str_t thing) {
    uint32_t index = 0;
    while (index < rules->address_count && !link_row_is(&rules->addresses[index], thing)) index++;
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
    pageaddress target = {0};
    if (!core_str_split_once(link, core_str_from_cstr(":"), &thing, &target.path[0])) return (core_str_t){0};
    uint32_t page = link_page_of(rules, thing);
    if (!link_page_open(look, page) || !core_buf_init(&out, look->words, sizeof look->words)) return (core_str_t){0};
    target.row = &rules->addresses[page];
    target.path_count = place_values(target.row->pattern) & UINT8_MAX;
    if (target.path_count == 0 && !core_str_eq(target.path[0], core_str_from_cstr("all"))) return (core_str_t){0};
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
