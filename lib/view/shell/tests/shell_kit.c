#include "lib/sim/testfit/testfit.h"
#include "lib/view/shell/tests/shell_kit.h"

#include <string.h>

enum { KIT_PROPS = 2048, KIT_DATA = 64, KIT_TEXT = 131072 };

typedef struct kit_storage {
    a2ui_view_comp_t comps[PANELS_COMPONENTS_MAX];
    a2ui_view_prop_t props[KIT_PROPS];
    a2ui_view_data_t data[KIT_DATA];
    char text[KIT_TEXT];
} kit_storage;

static shell_kit kit;
static shell_room kit_room;
static shell_sheet kit_sheet;
static panels_room kit_panels_room;
static panels_page kit_panels;
static kit_storage kit_storages[2];
static a2ui_view_surface_t kit_surfaces[2];
static a2ui_view_scratch_t kit_scratch;
static char kit_sent[SHELL_KIT_BYTES];
static uint32_t kit_present;
static bool kit_shown;

static uint32_t kit_draw(panels_pen *pen, const void *context) {
    (void)context;
    panels_part(pen, "", "Text");
    panels_text(pen, "text", core_str_from_cstr(pen->panel));
    return 1;
}

static const panels_row kit_rows[SHELL_KIT_PANELS] = {
    {.name = "runs", .title = "Runs", .draw = kit_draw, .parts_max = 4, .scrolls = true},
    {.name = "cost", .title = "Cost", .draw = kit_draw, .parts_max = 4, .scrolls = true},
    {.name = "alarms", .title = "Alarms", .draw = kit_draw, .parts_max = 4, .scrolls = true},
};

static core_str_t kit_str(const char *text) {
    return core_str_from_cstr(text);
}

static void kit_page(void) {
    kit_panels = (panels_page){.rows = kit_rows, .room = &kit_panels_room, .surface_id = kit_str("wall"), .catalog_id = kit_str("basic"),
                               .row_count = SHELL_KIT_PANELS};
    kit.entries[0] = (shell_entry){.name = "runs", .icon = "play", .label = kit_str("Runs")};
    kit.entries[1] = (shell_entry){.name = "money", .icon = "payment", .label = kit_str("Money"), .count = 3};
    kit.entries[2] = (shell_entry){.name = "more", .icon = "add", .label = kit_str("Add"), .place = SHELL_FOOT};
    kit.page = (shell_page){.panels = &kit_panels, .screens = &kit.screens, .entries = kit.entries, .figures = kit.figures,
                            .sources = kit.sources, .sheet = &kit_sheet, .main = kit_str("New run"), .entry_count = 3};
}

shell_kit *shell_kit_begin(void) {
    static const a2ui_view_caps_t caps = {PANELS_COMPONENTS_MAX, KIT_PROPS, KIT_DATA, KIT_TEXT};
    memset(&kit, 0, sizeof kit);
    for (uint32_t index = 0; index < 2; index++) {
        a2ui_view_mem_t memory = {kit_storages[index].comps, kit_storages[index].props, kit_storages[index].data, kit_storages[index].text};
        testfit_sure(a2ui_view_init(&kit_surfaces[index], &caps, &memory) == A2UI_VIEW_OK);
    }
    kit.standards[0] = (shell_standard){.key = kit_str("runs"), .name = kit_str("Runs"), .layout = kit_str("tabs(runs,cost)")};
    kit.standards[1] = (shell_standard){.key = kit_str("money"), .name = kit_str("Money"), .layout = kit_str("tabs(cost)")};
    kit.standard_count = 2;
    kit_shown = false;
    kit_page();
    testfit_sure(shell_begin(&kit.screens, &(shell_standards){.rows = kit.standards, .count = 2}, &kit_room));
    return &kit;
}

bool shell_kit_follow(void) {
    shell_standards standards = {.rows = kit.standards, .count = kit.standard_count};
    return shell_follow(&kit.screens, &standards, &kit_room);
}

static shell_rc kit_ask(const shell_wish *wish) {
    return shell_change(&kit.screens, wish, &kit_room);
}

shell_rc shell_kit_wish(core_str_t change, uint32_t base) {
    shell_wish wish = {.change = change, .rows = kit_rows, .row_count = SHELL_KIT_PANELS, .base = base};
    return kit_ask(&wish);
}

shell_rc shell_kit_change(const char *change) {
    return shell_kit_wish(kit_str(change), kit.screens.revision);
}

shell_rc shell_kit_name(const char *name) {
    shell_wish wish = {.change = kit_str("screen name"), .name = kit_str(name), .rows = kit_rows, .row_count = SHELL_KIT_PANELS};
    wish.base = kit.screens.revision;
    return kit_ask(&wish);
}

const char *shell_kit_layout(uint32_t screen) {
    return layouthistory_text(&kit.screens.rows[screen].history).ptr;
}

a2ui_view_rc_t shell_kit_show(void) {
    a2ui_view_surface_t *next = &kit_surfaces[1 - kit_present];
    a2ui_view_rc_t fault = shell_draw(&kit.page, next, &kit_scratch);
    core_buf_t out;
    if (fault != A2UI_VIEW_OK || !core_buf_init(&out, kit_sent, sizeof kit_sent)) return fault;
    fault = kit_shown ? a2ui_view_emit_diff(&kit_surfaces[kit_present], next, &kit_scratch, &out) : a2ui_view_emit_full(next, &kit_scratch, &out);
    if (fault != A2UI_VIEW_OK) return fault;
    kit_panels.known = kit_panels_room.known;
    kit_present = 1 - kit_present;
    kit_shown = true;
    return A2UI_VIEW_OK;
}

const char *shell_kit_sent(void) {
    return kit_sent;
}

const a2ui_view_surface_t *shell_kit_surface(void) {
    return &kit_surfaces[kit_present];
}

static const char *kit_text(core_str_t json) {
    static char text[SHELL_JSON_BYTES];
    if (json.len >= sizeof text) return "too long";
    memcpy(text, json.ptr, json.len);
    text[json.len] = '\0';
    return text;
}

const char *shell_kit_prop(const char *label, const char *key) {
    const a2ui_view_surface_t *surface = shell_kit_surface();
    for (size_t index = 0; index < surface->comp_count; index++) {
        const a2ui_view_comp_t *part = &surface->mem.comps[index];
        if (!core_str_eq(part->comp_id, kit_str(label))) continue;
        for (size_t prop = part->prop_start; prop < part->prop_start + part->prop_count; prop++) {
            if (core_str_eq(surface->mem.props[prop].key, kit_str(key))) return kit_text(surface->mem.props[prop].json);
        }
        return "no property";
    }
    return "none";
}

const char *shell_kit_data(const char *path) {
    const a2ui_view_surface_t *surface = shell_kit_surface();
    for (size_t index = 0; index < surface->data_count; index++) {
        if (core_str_eq(surface->mem.data[index].path, kit_str(path))) return kit_text(surface->mem.data[index].json);
    }
    return "none";
}

bool shell_kit_can_be_sent_anew(void) {
    static char anew[SHELL_KIT_BYTES];
    core_buf_t out;
    return core_buf_init(&out, anew, sizeof anew) && a2ui_view_emit_full(shell_kit_surface(), &kit_scratch, &out) == A2UI_VIEW_OK;
}
