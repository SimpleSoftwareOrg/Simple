#include "lib/sim/testfit/testfit.h"
#include "lib/view/panels/tests/panels_kit.h"

#include <string.h>

enum { PROPS = 2048, DATA = 64, TEXT = 131072, NAMES = 8192 };

typedef struct kit_storage {
    a2ui_view_comp_t comps[PANELS_COMPONENTS_MAX];
    a2ui_view_prop_t props[PROPS];
    a2ui_view_data_t data[DATA];
    char text[TEXT];
} kit_storage;

static const char *const names[PANELS_ROWS_MAX] = {"runs", "runs_tab", "cost", "alarms", "p04", "p05", "p06", "p07", "p08", "p09", "p10", "p11",
                                                   "p12",  "p13",      "p14",  "p15",    "p16", "p17", "p18", "p19", "p20", "p21", "p22", "p23"};
static panels_row rows[PANELS_ROWS_MAX];
static kit_size sizes[PANELS_ROWS_MAX];
static panels_room room;
static panels_page page;
static kit_storage storages[2];
static a2ui_view_surface_t surfaces[2];
static a2ui_view_scratch_t scratch;
static char sent[KIT_OUT_BYTES];
static uint32_t present;
static bool shown;

static uint32_t index_of(const char *name) {
    uint32_t index = 0;
    while (index + 1 < PANELS_ROWS_MAX && strcmp(names[index], name) != 0) index++;
    return index;
}

static void part_name(uint32_t part, char *bytes) {
    static const char digits[] = "0123456789";
    memcpy(bytes, "l000", sizeof "l000");
    bytes[1] = digits[part / 100 % 10];
    bytes[2] = digits[part / 10 % 10];
    bytes[3] = digits[part % 10];
}

static const char *parts_of(const kit_size *size) {
    static char parts[NAMES];
    char name[8];
    core_buf_t text;
    if (!core_buf_init(&text, parts, sizeof parts)) return "";
    for (uint32_t part = 1; part < size->components; part++) {
        part_name(part, name);
        if (part > 1) core_buf_put_char(&text, ' ');
        core_buf_put_str(&text, core_str_from_cstr(name));
    }
    return core_buf_cstr(&text);
}

static core_str_t signs(uint32_t count) {
    static char filler[KIT_SIGNS_MAX];
    if (filler[0] == '\0') memset(filler, 'x', sizeof filler);
    return (core_str_t){.ptr = filler, .len = count};
}

static void draw_values(panels_pen *pen, const kit_size *size) {
    static char json[KIT_SIGNS_MAX + 3];
    char name[8];
    core_buf_t text;
    if (!core_buf_init(&text, json, sizeof json)) return;
    core_buf_put_char(&text, '"');
    core_buf_put_str(&text, signs(size->value_signs));
    core_buf_put_char(&text, '"');
    for (uint32_t value = 0; value < size->values; value++) {
        part_name(value, name);
        panels_data(pen, name, core_buf_str(&text));
    }
}

static uint32_t draw(panels_pen *pen, const void *context) {
    const kit_size *every = context;
    const kit_size *size = &every[index_of(pen->panel)];
    char name[8];
    panels_part(pen, "", "Column");
    panels_children(pen, parts_of(size));
    for (uint32_t part = 1; part < size->components; part++) {
        part_name(part, name);
        panels_part(pen, name, "Text");
        panels_text(pen, "text", size->signs == 0 ? core_str_from_cstr(pen->panel) : signs(size->signs));
    }
    draw_values(pen, size);
    return size->drawn;
}

void panels_kit_begin(void) {
    static const a2ui_view_caps_t caps = {PANELS_COMPONENTS_MAX, PROPS, DATA, TEXT};
    for (uint32_t index = 0; index < PANELS_ROWS_MAX; index++) {
        rows[index] = (panels_row){.name = names[index], .title = names[index], .draw = draw, .parts_max = PANELS_PARTS_MAX};
        sizes[index] = (kit_size){.components = 2, .drawn = 2};
    }
    for (uint32_t index = 0; index < 2; index++) {
        a2ui_view_mem_t memory = {storages[index].comps, storages[index].props, storages[index].data, storages[index].text};
        testfit_sure(a2ui_view_init(&surfaces[index], &caps, &memory) == A2UI_VIEW_OK);
    }
    page = (panels_page){.rows = rows, .context = sizes, .room = &room, .surface_id = core_str_from_cstr("wall"),
                         .catalog_id = core_str_from_cstr("basic"), .standard = core_str_from_cstr("tabs(runs)"), .row_count = PANELS_ROWS_MAX};
    shown = false;
}

panels_row *panels_kit_row(const char *name) {
    return &rows[index_of(name)];
}

kit_size *kit_size_of(const char *name) {
    return &sizes[index_of(name)];
}

void kit_table_ends_before(const char *name) {
    page.row_count = index_of(name);
}

void kit_frame(const panels_frame *frame) {
    static panels_frame saved_frame;
    if (frame != NULL) {
        saved_frame = *frame;
        page.frame = &saved_frame;
    } else {
        page.frame = NULL;
    }
}

bool kit_can_take(const char *change) {
    return panels_can_take(rows, page.row_count, core_str_from_cstr(change));
}

a2ui_view_rc_t kit_show(const char *layout) {
    a2ui_view_surface_t *next = &surfaces[1 - present];
    a2ui_view_rc_t fault;
    core_buf_t out;
    page.layout = core_str_from_cstr(layout);
    page.revision++;
    fault = panels_render(&page, next, &scratch);
    if (fault != A2UI_VIEW_OK) return fault;
    if (!core_buf_init(&out, sent, sizeof sent)) return A2UI_VIEW_BAD_ARG;
    fault = shown ? a2ui_view_emit_diff(&surfaces[present], next, &scratch, &out) : a2ui_view_emit_full(next, &scratch, &out);
    if (fault != A2UI_VIEW_OK) return fault;
    page.known = room.known;
    present = 1 - present;
    shown = true;
    return A2UI_VIEW_OK;
}

const char *kit_sent(void) {
    return sent;
}

const a2ui_view_surface_t *kit_surface(void) {
    return &surfaces[present];
}

const panels_known *kit_known(void) {
    return &page.known;
}

static const a2ui_view_comp_t *find(const char *label) {
    const a2ui_view_surface_t *surface = kit_surface();
    for (size_t index = 0; index < surface->comp_count; index++) {
        if (core_str_eq(surface->mem.comps[index].comp_id, core_str_from_cstr(label))) return &surface->mem.comps[index];
    }
    return NULL;
}

bool kit_has(const char *label) {
    return find(label) != NULL;
}

const char *kit_prop(const char *label, const char *key) {
    static char json[PANELS_JSON_MAX];
    const a2ui_view_comp_t *component = find(label);
    for (size_t index = 0; component != NULL && index < component->prop_count; index++) {
        const a2ui_view_prop_t *prop = &kit_surface()->mem.props[component->prop_start + index];
        if (!core_str_eq(prop->key, core_str_from_cstr(key)) || prop->json.len >= sizeof json) continue;
        memcpy(json, prop->json.ptr, prop->json.len);
        json[prop->json.len] = '\0';
        return json;
    }
    return "none";
}

uint32_t panels_kit_count(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(sent, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

uint32_t kit_longest_line(void) {
    size_t longest = 0;
    for (const char *line = sent; *line != '\0'; line += strcspn(line, "\n") + 1) {
        size_t length = strcspn(line, "\n") + 1;
        longest = length > longest ? length : longest;
    }
    return longest & UINT32_MAX;
}

bool kit_can_be_sent_anew(void) {
    static char anew[KIT_OUT_BYTES];
    core_buf_t out;
    return core_buf_init(&out, anew, sizeof anew) && a2ui_view_emit_full(kit_surface(), &scratch, &out) == A2UI_VIEW_OK;
}
