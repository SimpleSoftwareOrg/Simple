#include "lib/fmt/url/url.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

enum { LINK_PLAIN = 64 };

static core_str_t link_address(const blockpage_work *work, core_str_t name) {
    const blockpage_page *page = &work->build->page;
    for (uint32_t index = 0; page->links != NULL && index < page->link_count; index++) {
        const blockpage_link *link = &page->links[index];
        if (!core_str_eq(link->name, name)) continue;
        return link->address.len <= SCREENFRAME_LINK_BYTES && http_url_opens(link->address) ? link->address : (core_str_t){0};
    }
    return (core_str_t){0};
}

static bool link_missing(const blockpage_work *work, const screendoc_part *part) {
    core_str_t name = screendoc_link_of(json_obj_get(part->value, core_str_from_cstr("action")));
    return name.len > 0 && link_address(work, name).len == 0;
}

bool blockpage_part_plain(const blockpage_work *work, uint32_t index) {
    if (index >= LINK_PLAIN || (work->block->plain >> index & 1) == 0) return false;
    return core_str_eq(frame_key(work->block->doc->parts[index].value, "component"), core_str_from_cstr("Button"));
}

static bool link_arrow(const blockpage_work *work, const screendoc_part *part) {
    if (part->button == 0 || !blockpage_part_plain(work, part->button - 1)) return false;
    if (!core_str_eq(frame_key(part->value, "component"), core_str_from_cstr("Icon"))) return false;
    core_str_t name = frame_key(part->value, "name");
    return core_str_eq(name, core_str_from_cstr("arrowForward")) || core_str_eq(name, core_str_from_cstr("chevronRight"));
}

bool blockpage_link_gone(const blockpage_work *work, const screendoc_part *part) {
    const screendoc *doc = work->block->doc;
    return link_missing(work, part) || link_arrow(work, part) || (part->button > 0 && link_missing(work, &doc->parts[part->button - 1]));
}

bool blockpage_name_gone(const blockpage_work *work, core_str_t name) {
    const screendoc *doc = work->block->doc;
    for (uint32_t index = 0; index < doc->part_count; index++) {
        if (core_str_eq(doc->parts[index].name, name)) return blockpage_link_gone(work, &doc->parts[index]);
    }
    return false;
}

bool blockpage_link_put(blockpage_work *work, const json_value_t *action) {
    core_str_t name = screendoc_link_of(action);
    if (name.len == 0) return false;
    frame_put(&work->parts, "{'functionCall':{'@call':'openUrl','args':{'url':", name);
    frame_put_string(&work->parts, link_address(work, name));
    frame_put(&work->parts, "}}}", name);
    return true;
}
