#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { LIST_NAME_BYTES = 48 };

static bool list_named(const pageblocks *look, uint32_t index, core_str_t name) {
    char place[LIST_NAME_BYTES];
    core_buf_t own;
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    uint32_t list = index % SCREENBLOCK_SOURCES;
    bool first = true;
    if (bound == NULL || list >= pageblocks_shown(bound->part) || bound->part->words[list].many == NULL) return false;
    for (uint32_t earlier = 0; earlier < list; earlier++) first = first && bound->part->words[earlier].many == NULL;
    if (!core_buf_init(&own, place, sizeof place)) return false;
    core_str_t source = first ? (core_str_t){0} : core_str_from_cstr(bound->part->drawn->sources[list].name);
    blockpage_list_name(&own, look->plan.blocks[index / SCREENBLOCK_SOURCES].key, source, first);
    return !core_buf_overflow(&own) && core_str_eq(core_buf_str(&own), name);
}

core_str_t pageblocks_after(const pageblocks *look, uint32_t index) {
    const pageblocks_bound *bound = pageblocks_bound_of(look, index / SCREENBLOCK_SOURCES);
    return pageblocks_joined(bound) ? (core_str_t){0} : look->slots[index].after;
}

void pageblocks_after_plan(pageblocks *look) {
    core_str_t name = {0};
    core_str_t row = {0};
    for (uint32_t index = 0; index < look->address.named_count; index++) {
        const pageaddress_named *named = &look->address.named[index];
        if (named->name == PAGEADDRESS_AFTER) (void)core_str_split_once(named->value, core_str_from_cstr("."), &name, &row);
    }
    for (uint32_t index = 0; name.len > 0 && index < look->plan.block_count * SCREENBLOCK_SOURCES; index++) {
        if (list_named(look, index, name)) look->slots[index].after = row;
    }
}
