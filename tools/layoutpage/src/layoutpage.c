#include "tools/layoutpage/layoutpage.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"

static const char surface_id[] = "layoutpage";
static const char catalog_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char standard[] = "row(600:tabs(runs,alarms),400:column(500:tabs(machines),500:tabs(cost)))";

static bool draw_next(layoutpage *page) {
    a2ui_view_surface_t *next = &page->surfaces[1 - page->present];
    const panels_page wanted = {
        .rows = layoutpage_rows,
        .room = &page->room,
        .surface_id = core_str_from_cstr(surface_id),
        .catalog_id = core_str_from_cstr(catalog_id),
        .layout = layouthistory_text(&page->history),
        .standard = core_str_from_cstr(standard),
        .known = page->known,
        .row_count = layoutpage_row_count,
        .revision = page->history.revision,
    };
    return panels_render(&wanted, next, &page->scratch) == A2UI_VIEW_OK;
}

static void keep_next(layoutpage *page) {
    page->present = 1 - page->present;
    page->known = page->room.known;
}

static bool send_again(layoutpage *page, core_buf_t *answer) {
    const a2ui_view_surface_t *shown = &page->surfaces[page->present];
    for (size_t index = 0; index < shown->data_count; index++) {
        const a2ui_view_data_t *value = &shown->mem.data[index];
        const a2ui_update_data_t line = {shown->version, shown->surface_id, value->path, true, value->json};
        if (!core_str_starts_with(value->path, core_str_from_cstr("/dock/"))) continue;
        if (a2ui_encode_update_data_model(answer, &page->scratch.wire, &line) != A2UI_OUT_OK) return false;
    }
    return true;
}

static bool read_wish(layoutpage *page, core_str_t context, layouthistory_wish *wish) {
    static const json_limits_t limits = {.max_depth = 8, .max_input = LAYOUTPAGE_LINE_MAX, .max_string = 1024, .max_elements = 64};
    const json_value_t *root = NULL;
    core_arena_t arena;
    uint64_t base = 0;
    if (!core_arena_init(&arena, page->arena, sizeof page->arena)) return false;
    if (json_parse(&arena, context, &limits, (json_output_t){&root, NULL}) != JSON_OK) return false;
    if (!json_get_str(json_obj_get(root, core_str_from_cstr("change")), &wish->change)) return false;
    if (!json_get_u64(json_obj_get(root, core_str_from_cstr("base")), &base) || base > UINT32_MAX) return false;
    wish->base = (uint32_t)base;
    return true;
}

static bool is_ours(const a2ui_in_event_t *event) {
    core_str_t name = {.ptr = event->action.name, .len = event->action.name_len};
    core_str_t surface = {.ptr = event->action.surface_id, .len = event->action.surface_id_len};
    return event->kind == A2UI_IN_ACTION && event->action.has_context && core_str_eq(name, core_str_from_cstr("layout.change")) &&
           core_str_eq(surface, core_str_from_cstr(surface_id));
}

layoutpage_rc layoutpage_begin(layoutpage *page, core_buf_t *answer) {
    static const a2ui_view_caps_t caps = {PANELS_COMPONENTS_MAX, LAYOUTPAGE_PROPS_MAX, LAYOUTPAGE_DATA_MAX, LAYOUTPAGE_TEXT_MAX};
    memset(page, 0, sizeof *page);
    for (uint32_t index = 0; index < 2; index++) {
        layoutpage_store *store = &page->stores[index];
        const a2ui_view_mem_t memory = {store->components, store->props, store->data, store->text};
        if (a2ui_view_init(&page->surfaces[index], &caps, &memory) != A2UI_VIEW_OK) return LAYOUTPAGE_BROKEN;
    }
    if (layouthistory_begin(&page->history, core_str_from_cstr(standard), &page->changing) != LAYOUT_OK) return LAYOUTPAGE_BROKEN;
    if (!draw_next(page)) return LAYOUTPAGE_BROKEN;
    keep_next(page);
    return a2ui_view_emit_full(&page->surfaces[page->present], &page->scratch, answer) == A2UI_VIEW_OK ? LAYOUTPAGE_SHOWN : LAYOUTPAGE_BROKEN;
}

layoutpage_rc layoutpage_line(layoutpage *page, core_str_t line, core_buf_t *answer) {
    const a2ui_view_surface_t *shown = &page->surfaces[page->present];
    layouthistory_wish wish = {0};
    core_str_t context;
    if (!a2ui_decode_line(&page->reading, line, &page->event) || !is_ours(&page->event)) return LAYOUTPAGE_NO_ACTION;
    context = (core_str_t){.ptr = line.ptr + page->event.action.context.offset, .len = page->event.action.context.len};
    if (!read_wish(page, context, &wish)) return LAYOUTPAGE_NO_ACTION;
    if (!panels_can_take(layoutpage_rows, layoutpage_row_count, wish.change) ||
        layouthistory_change(&page->history, &wish, &page->changing) != LAYOUT_OK) {
        return send_again(page, answer) ? LAYOUTPAGE_REFUSED : LAYOUTPAGE_BROKEN;
    }
    if (!draw_next(page)) return LAYOUTPAGE_BROKEN;
    if (a2ui_view_emit_diff(shown, &page->surfaces[1 - page->present], &page->scratch, answer) != A2UI_VIEW_OK) return LAYOUTPAGE_BROKEN;
    keep_next(page);
    return LAYOUTPAGE_SHOWN;
}
