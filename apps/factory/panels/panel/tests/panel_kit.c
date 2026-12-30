#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

enum { KIT_PROPS = 2048, KIT_DATA = 128, KIT_TEXT = 262144, KIT_LAYOUT = 32, KIT_ACTIONS = 32768, KIT_PATHS = 8192 };
enum { KIT_NOW = 100000, KIT_YOUNG = 180, KIT_LATE = 2400, KIT_SINCE = 7200, KIT_GOOD_FOR = 600, KIT_LATER = 61 };

typedef struct kit_storage {
    a2ui_view_comp_t comps[PANELS_COMPONENTS_MAX];
    a2ui_view_prop_t props[KIT_PROPS];
    a2ui_view_data_t data[KIT_DATA];
    char text[KIT_TEXT];
} kit_storage;

static kit_storage kit_store;
static a2ui_view_surface_t kit_surface;
static a2ui_view_scratch_t kit_scratch;
static panels_room kit_room;
static char kit_page[KIT_TEXT];
static char kit_word[KIT_TEXT];
static char kit_actions[KIT_ACTIONS];
static bool kit_long;
static uint64_t kit_facts[PANEL_KIT_FACTS / sizeof(uint64_t)];

static core_str_t kit_str(const char *words) {
    return core_str_from_cstr(words);
}

panel_head panel_kit_head(void) {
    panel_head head = {.now_s = KIT_NOW, .heard_s = KIT_NOW - KIT_YOUNG, .good_for_s = KIT_GOOD_FOR, .since_s = KIT_NOW - KIT_SINCE,
                       .total = 1, .scope = PANEL_SCOPE_ONE};
    testfit_sure(panel_project_set(&head.project, 7, kit_str("Quince")));
    return head;
}

static bool kit_layout(const char *name, core_buf_t *layout) {
    core_buf_put_str(layout, kit_str("tabs("));
    core_buf_put_str(layout, kit_str(name));
    core_buf_put_char(layout, ')');
    return !core_buf_overflow(layout);
}

static bool kit_emit(void) {
    core_buf_t out;
    return core_buf_init(&out, kit_page, sizeof kit_page) && a2ui_view_emit_full(&kit_surface, &kit_scratch, &out) == A2UI_VIEW_OK;
}

bool panel_kit_draws(const panel_kit_panel *panel, const void *facts) {
    static const a2ui_view_caps_t caps = {PANELS_COMPONENTS_MAX, KIT_PROPS, KIT_DATA, KIT_TEXT};
    a2ui_view_mem_t memory = {kit_store.comps, kit_store.props, kit_store.data, kit_store.text};
    const panels_row row = {.name = panel->name, .title = "Panel", .draw = panel->draw, .parts_max = panel->parts_max};
    char bytes[KIT_LAYOUT];
    core_buf_t layout;
    panels_page page = {.rows = &row, .context = facts, .room = &kit_room, .surface_id = kit_str("wall"), .catalog_id = kit_str("basic"),
                        .row_count = 1, .revision = 1};
    kit_page[0] = '\0';
    if (a2ui_view_init(&kit_surface, &caps, &memory) != A2UI_VIEW_OK) return false;
    if (!core_buf_init(&layout, bytes, sizeof bytes) || !kit_layout(panel->name, &layout)) return false;
    page.layout = core_buf_str(&layout);
    page.standard = page.layout;
    if (panels_render(&page, &kit_surface, &kit_scratch) != A2UI_VIEW_OK || !kit_emit()) return false;
    return strstr(kit_page, "so it is not shown") == NULL && strstr(kit_page, "no room left on this page") == NULL;
}

const char *panel_kit_page(void) {
    return kit_page;
}

static const char *kit_copy(core_str_t text) {
    if (text.len >= sizeof kit_word) return "too long";
    memcpy(kit_word, text.ptr, text.len);
    kit_word[text.len] = '\0';
    return kit_word;
}

const char *panel_kit_prop(const char *label, const char *key) {
    for (size_t index = 0; index < kit_surface.comp_count; index++) {
        const a2ui_view_comp_t *part = &kit_surface.mem.comps[index];
        if (!core_str_eq(part->comp_id, kit_str(label))) continue;
        for (size_t place = 0; place < part->prop_count; place++) {
            const a2ui_view_prop_t *prop = &kit_surface.mem.props[part->prop_start + place];
            if (core_str_eq(prop->key, kit_str(key))) return kit_copy(prop->json);
        }
    }
    return "none";
}

const char *panel_kit_data(const char *path) {
    for (size_t index = 0; index < kit_surface.data_count; index++) {
        if (core_str_eq(kit_surface.mem.data[index].path, kit_str(path))) return kit_copy(kit_surface.mem.data[index].json);
    }
    return "none";
}

static panel_head kit_take(const panel_kit_panel *panel) {
    panel_head head;
    memset(kit_facts, 0, sizeof kit_facts);
    memcpy(kit_facts, panel->facts, panel->facts_bytes);
    memcpy(&head, kit_facts, sizeof head);
    return head;
}

static bool kit_draws_with(const panel_kit_panel *panel, const panel_head *head) {
    memcpy(kit_facts, head, sizeof *head);
    return panel_kit_draws(panel, kit_facts);
}

static bool kit_shows(const char *words) {
    return strstr(kit_page, words) != NULL;
}

static bool kit_draws_empty(const panel_kit_panel *panel, uint64_t heard_s) {
    panel_head head = panel_kit_head();
    memset(kit_facts, 0, sizeof kit_facts);
    head.total = 0;
    head.heard_s = heard_s;
    return kit_draws_with(panel, &head);
}

static panel_kit_fault kit_judge_words(const panel_kit_panel *panel, const panel_row *row) {
    if (!kit_draws_empty(panel, 0)) return PANEL_KIT_NOT_DRAWN;
    if (!kit_shows("Quince")) return PANEL_KIT_NO_PROJECT;
    if (!kit_shows(row->unknown) || kit_shows(row->empty)) return PANEL_KIT_ONE_SENTENCE;
    if (!kit_draws_empty(panel, KIT_NOW - KIT_YOUNG)) return PANEL_KIT_NOT_DRAWN;
    if (!kit_shows("Quince")) return PANEL_KIT_NO_PROJECT;
    if (!kit_shows(row->empty) || kit_shows(row->unknown)) return PANEL_KIT_ONE_SENTENCE;
    if (!kit_shows("3 min")) return PANEL_KIT_NO_AGE;
    return PANEL_KIT_FINE;
}

static panel_kit_fault kit_judge_filled(const panel_kit_panel *panel, const panel_row *row) {
    panel_head head = kit_take(panel);
    testfit_sure(panel_project_set(&head.project, 8, kit_str("Medlar")));
    head.scope = PANEL_SCOPE_ONE;
    head.heard_s = head.now_s - KIT_LATE;
    head.since_s = head.now_s - KIT_SINCE;
    head.total = head.total == 0 ? 1 : head.total;
    if (!kit_draws_with(panel, &head)) return PANEL_KIT_NOT_DRAWN;
    if (!kit_shows("Medlar")) return PANEL_KIT_NO_PROJECT;
    if (kit_shows(row->empty) || kit_shows(row->unknown)) return PANEL_KIT_SAYS_NOTHING;
    return kit_shows("40 min") ? PANEL_KIT_FINE : PANEL_KIT_NO_AGE;
}

static void kit_keep_values(core_buf_t *line, const char *json, const char *key, size_t bytes) {
    for (const char *place = strchr(json, '"'); place != NULL; place = strchr(place, '"')) {
        place++;
        if (strncmp(place, key, bytes) != 0 || strncmp(place + bytes, "\":", 2) != 0) continue;
        place += bytes + 2;
        core_buf_put(line, place, *place == '"' ? strcspn(place + 1, "\"") + 1 : strcspn(place, ",}]"));
        core_buf_put_char(line, '\n');
    }
}

static void kit_keep_bound(core_buf_t *line, const char *path, size_t bytes) {
    const bool whole = path[0] == '/';
    for (size_t index = 0; index < kit_surface.data_count; index++) {
        const a2ui_view_data_t *data = &kit_surface.mem.data[index];
        if (!whole) kit_keep_values(line, kit_copy(data->json), path, bytes);
        if (!whole || data->path.len > bytes || memcmp(data->path.ptr, path, data->path.len) != 0) continue;
        core_buf_put_str(line, data->json);
        core_buf_put_char(line, '\n');
    }
}

static void kit_keep_paths(core_buf_t *line, core_str_t action) {
    static const char start[] = "\"@path\":\"";
    static char bytes[KIT_PATHS];
    if (action.len >= sizeof bytes) {
        kit_long = true;
        return;
    }
    memcpy(bytes, action.ptr, action.len);
    bytes[action.len] = '\0';
    for (const char *place = strstr(bytes, start); place != NULL; place = strstr(place, start)) {
        place += sizeof start - 1;
        kit_keep_bound(line, place, strcspn(place, "\""));
    }
}

static void kit_keep_actions(core_buf_t *line) {
    for (size_t index = 0; index < kit_surface.prop_count; index++) {
        const a2ui_view_prop_t *prop = &kit_surface.mem.props[index];
        if (!core_str_eq(prop->key, kit_str("action"))) continue;
        core_buf_put_str(line, prop->json);
        core_buf_put_char(line, '\n');
        kit_keep_paths(line, prop->json);
    }
}

static bool kit_actions_at(const panel_kit_panel *panel, uint64_t later_s, core_buf_t *line) {
    panel_head head = kit_take(panel);
    head.now_s += later_s;
    if (!kit_draws_with(panel, &head)) return false;
    kit_long = false;
    kit_keep_actions(line);
    return !core_buf_overflow(line) && !kit_long;
}

static panel_kit_fault kit_judge_presses(const panel_kit_panel *panel) {
    static char later[KIT_ACTIONS];
    core_buf_t first;
    core_buf_t second;
    if (!core_buf_init(&first, kit_actions, sizeof kit_actions) || !core_buf_init(&second, later, sizeof later)) return PANEL_KIT_NOT_DRAWN;
    if (!kit_actions_at(panel, 0, &first) || !kit_actions_at(panel, KIT_LATER, &second)) return PANEL_KIT_NOT_DRAWN;
    return strcmp(kit_actions, later) == 0 ? PANEL_KIT_FINE : PANEL_KIT_CLOCK_IN_PRESS;
}

static panel_kit_fault kit_judge_unsound(const panel_kit_panel *panel) {
    panel_head head = kit_take(panel);
    head.scope = PANEL_SCOPE_NOT_SAID;
    return kit_draws_with(panel, &head) ? PANEL_KIT_DRAWS_UNSOUND : PANEL_KIT_FINE;
}

panel_kit_fault panel_kit_judge(const panel_kit_panel *panel) {
    const panel_row *row = panel_find(kit_str(panel->name));
    panel_kit_fault fault;
    if (row == NULL || row->facts_bytes != panel->facts_bytes || panel->facts_bytes > sizeof kit_facts) return PANEL_KIT_NO_ROW;
    fault = kit_judge_words(panel, row);
    if (fault == PANEL_KIT_FINE) fault = kit_judge_filled(panel, row);
    if (fault == PANEL_KIT_FINE) fault = kit_judge_presses(panel);
    return fault == PANEL_KIT_FINE ? kit_judge_unsound(panel) : fault;
}
