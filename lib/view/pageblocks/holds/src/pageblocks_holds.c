#include "lib/view/pageblocks/holds/pageblocks_holds.h"
#include "lib/base/core/parse.h"
#include "lib/view/screenframe/screenframe.h"

enum { PAGEBLOCKS_HOLDS_COMPONENTS, PAGEBLOCKS_HOLDS_VALUES, PAGEBLOCKS_HOLDS_BYTES, PAGEBLOCKS_HOLDS_KEPT, PAGEBLOCKS_HOLDS_NUMBERS };

static bool pageblocks_holds_part(core_str_t *rest, const char *mark, core_str_t *part) {
    core_str_t after = {0};
    bool more = core_str_split_once(*rest, core_str_from_cstr(mark), part, &after);
    *rest = after;
    return part->len > 0 && (!more || after.len > 0);
}

static bool pageblocks_holds_number(core_str_t *rest, uint64_t *number) {
    core_str_t part = {0};
    return pageblocks_holds_part(rest, ".", &part) && core_parse_u64(part, number);
}

static bool pageblocks_holds_weight(core_str_t rest, screenframe_held *held) {
    uint64_t numbers[PAGEBLOCKS_HOLDS_NUMBERS] = {[PAGEBLOCKS_HOLDS_KEPT] = SCREENFRAME_ROOM_KEPT};
    for (uint32_t index = 0; index < PAGEBLOCKS_HOLDS_NUMBERS; index++) {
        if (rest.len == 0 && index == PAGEBLOCKS_HOLDS_KEPT) break;
        if (!pageblocks_holds_number(&rest, &numbers[index])) return false;
    }
    *held = (screenframe_held){.components = numbers[PAGEBLOCKS_HOLDS_COMPONENTS], .values = numbers[PAGEBLOCKS_HOLDS_VALUES],
                               .bytes = numbers[PAGEBLOCKS_HOLDS_BYTES], .kept = numbers[PAGEBLOCKS_HOLDS_KEPT]};
    return rest.len == 0;
}

static bool pageblocks_holds_entry(core_str_t entry, blockpage_page *page) {
    core_str_t rest = entry;
    uint32_t index = page->surface_count;
    if (index == BLOCKPAGE_SURFACES || !pageblocks_holds_part(&rest, ".", &page->surfaces[index])) return false;
    if (!pageblocks_holds_part(&rest, ".", &page->stamp) || page->stamp.len != BLOCKPAGE_STAMP) return false;
    page->surface_count++;
    return pageblocks_holds_weight(rest, &page->held[index]);
}

bool pageblocks_holds_read(core_str_t holds, blockpage_page *page) {
    core_str_t rest = holds;
    char bytes[BLOCKPAGE_KEY];
    core_buf_t name;
    while (rest.len > 0) {
        core_str_t entry = {0};
        if (!pageblocks_holds_part(&rest, ",", &entry) || !pageblocks_holds_entry(entry, page)) return false;
    }
    return core_buf_init(&name, bytes, sizeof bytes) && screenframe_surface_next(&name, page->surfaces, page->surface_count);
}
