#include "lib/sim/testfit/testfit.h"
#include "lib/view/rowspanel/tests/rowspanel_kit.h"

#include <string.h>

enum { KIT_PROPS = 512, KIT_DATA = 64, KIT_TEXT = 131072, KIT_NAME = 8, KIT_KEYS = 1024 };

typedef struct kit_storage {
    a2ui_view_comp_t comps[PANELS_COMPONENTS_MAX];
    a2ui_view_prop_t props[KIT_PROPS];
    a2ui_view_data_t data[KIT_DATA];
    char text[KIT_TEXT];
} kit_storage;

static rowspanel_row kit_rows[ROWSPANEL_KIT_ROWS];
static char kit_names[ROWSPANEL_KIT_ROWS][KIT_NAME];
static rowspanel_list kit_list;
static rowspanel_room kit_room;
static panels_room kit_page_room;
static panels_page kit_page;
static kit_storage kit_storages[2];
static a2ui_view_surface_t kit_surfaces[2];
static a2ui_view_scratch_t kit_scratch;
static char kit_out[ROWSPANEL_KIT_BYTES];
static char kit_text[ROWSPANEL_KIT_BYTES];
static uint32_t kit_present;
static uint32_t kit_parts;
static bool kit_shown;

static core_str_t kit_words(const char *words) {
    return core_str_from_cstr(words);
}

static uint32_t kit_draw(panels_pen *pen, const void *context) {
    kit_parts = rowspanel_draw(pen, context, &kit_room);
    return kit_parts;
}

static uint32_t kit_draw_note(panels_pen *pen, const void *context) {
    (void)context;
    panels_part(pen, "", "Text");
    panels_text(pen, "text", kit_words("Nothing to see"));
    return 1;
}

static void kit_fill_rows(void) {
    for (uint32_t index = 0; index < ROWSPANEL_KIT_ROWS; index++) {
        core_buf_t name;
        if (!core_buf_init(&name, kit_names[index], KIT_NAME)) return;
        core_buf_put_char(&name, 'k');
        core_buf_put_u64(&name, index);
        kit_rows[index] = (rowspanel_row){.key = core_buf_str(&name), .title = core_buf_str(&name)};
    }
}

void rowspanel_kit_table(const panels_row *rows, uint32_t count, const void *context) {
    static const a2ui_view_caps_t caps = {PANELS_COMPONENTS_MAX, KIT_PROPS, KIT_DATA, KIT_TEXT};
    for (uint32_t index = 0; index < 2; index++) {
        a2ui_view_mem_t memory = {kit_storages[index].comps, kit_storages[index].props, kit_storages[index].data, kit_storages[index].text};
        testfit_sure(a2ui_view_init(&kit_surfaces[index], &caps, &memory) == A2UI_VIEW_OK);
    }
    kit_page = (panels_page){.rows = rows, .context = context, .room = &kit_page_room, .surface_id = kit_words("wall"),
                             .catalog_id = kit_words("basic"), .standard = kit_words("tabs(note)"), .row_count = count};
    kit_shown = false;
    kit_parts = 0;
}

rowspanel_list *rowspanel_kit_begin(void) {
    static const panels_row table[] = {
        {.name = "runs", .title = "Runs", .draw = kit_draw, .parts_max = ROWSPANEL_PARTS_MAX},
        {.name = "note", .title = "Note", .draw = kit_draw_note, .parts_max = 2},
    };
    kit_fill_rows();
    kit_list = (rowspanel_list){
        .title = kit_words("Runs"), .says = kit_words("All are well"), .empty = kit_words("Nothing runs"),
        .unknown = kit_words("No news since 14:02"), .more = kit_words("# more"), .open = kit_words("run.open"),
        .all = kit_words("run.all"), .rows = kit_rows, .news = {.heard = 1000, .now = 1000, .good_for = 500},
        .row_count = 3, .total = 3, .form = ROWSPANEL_LIST,
    };
    for (uint32_t state = 1; state < ROWSPANEL_STATES; state++) kit_list.words[state] = kit_words("Word");
    rowspanel_kit_table(table, sizeof table / sizeof *table, &kit_list);
    return &kit_list;
}

rowspanel_row *rowspanel_kit_row(uint32_t index) {
    return &kit_rows[index];
}

a2ui_view_rc_t rowspanel_kit_show(const char *layout) {
    a2ui_view_surface_t *next = &kit_surfaces[1 - kit_present];
    a2ui_view_rc_t fault;
    core_buf_t out;
    kit_page.layout = kit_words(layout);
    kit_page.revision++;
    fault = panels_render(&kit_page, next, &kit_scratch);
    if (fault != A2UI_VIEW_OK) return fault;
    if (!core_buf_init(&out, kit_out, sizeof kit_out)) return A2UI_VIEW_BAD_ARG;
    fault = kit_shown ? a2ui_view_emit_diff(&kit_surfaces[kit_present], next, &kit_scratch, &out) : a2ui_view_emit_full(next, &kit_scratch, &out);
    if (fault != A2UI_VIEW_OK) return fault;
    kit_page.known = kit_page_room.known;
    kit_present = 1 - kit_present;
    kit_shown = true;
    return A2UI_VIEW_OK;
}

const char *rowspanel_kit_sent(void) {
    return kit_out;
}

uint32_t rowspanel_kit_drawn(void) {
    return kit_parts;
}

static const char *kit_copy(core_str_t text) {
    if (text.len >= sizeof kit_text) return "too long";
    memcpy(kit_text, text.ptr, text.len);
    kit_text[text.len] = '\0';
    return kit_text;
}

const char *rowspanel_kit_prop(const char *label, const char *key) {
    const a2ui_view_surface_t *surface = &kit_surfaces[kit_present];
    for (size_t index = 0; index < surface->comp_count; index++) {
        const a2ui_view_comp_t *part = &surface->mem.comps[index];
        if (!core_str_eq(part->comp_id, kit_words(label))) continue;
        for (size_t place = 0; place < part->prop_count; place++) {
            const a2ui_view_prop_t *prop = &surface->mem.props[part->prop_start + place];
            if (core_str_eq(prop->key, kit_words(key))) return kit_copy(prop->json);
        }
    }
    return "none";
}

const char *rowspanel_kit_data(const char *path) {
    const a2ui_view_surface_t *surface = &kit_surfaces[kit_present];
    for (size_t index = 0; index < surface->data_count; index++) {
        if (core_str_eq(surface->mem.data[index].path, kit_words(path))) return kit_copy(surface->mem.data[index].json);
    }
    return "none";
}

const char *rowspanel_kit_keys(void) {
    static const char start[] = "\"key\":\"";
    static char keys[KIT_KEYS];
    core_buf_t line;
    if (!core_buf_init(&line, keys, sizeof keys)) return "";
    for (const char *place = strstr(rowspanel_kit_data("/runsC/rows"), start); place != NULL; place = strstr(place, start)) {
        place += sizeof start - 1;
        if (core_buf_len(&line) > 0) core_buf_put_char(&line, ' ');
        core_buf_put(&line, place, strcspn(place, "\""));
    }
    return core_buf_cstr(&line);
}

uint32_t rowspanel_kit_components(const char *start) {
    const a2ui_view_surface_t *surface = &kit_surfaces[kit_present];
    uint32_t count = 0;
    for (size_t index = 0; index < surface->comp_count; index++) {
        if (core_str_starts_with(surface->mem.comps[index].comp_id, kit_words(start))) count++;
    }
    return count;
}
