#include "lib/sim/testfit/testfit.h"
#include "lib/view/mockup/tests/mockup_kit.h"

#include <string.h>

enum { KIT_COMPONENTS = 640, KIT_PROPS = 4096, KIT_DATA = 160, KIT_TEXTS = 65536 };

typedef struct kit_storage {
    a2ui_view_comp_t comps[KIT_COMPONENTS];
    a2ui_view_prop_t props[KIT_PROPS];
    a2ui_view_data_t data[KIT_DATA];
    char text[MOCKUP_KIT_BYTES];
} kit_storage;

const char mockup_kit_about[] = "{\"title\":\"Pay\",\"why\":{\"1\":\"One button\"}}";

static const char kit_create[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"page\",\"catalogId\":"
                                 "\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n";
static mockup_file kit_files[MOCKUP_FILES_MAX + 1];
static uint32_t kit_file_count;
static mockup_set kit_set;
static mockup_room kit_room;
static kit_storage kit_storages[2];
static a2ui_view_surface_t kit_surfaces[2];
static a2ui_view_scratch_t kit_scratch;
static uint32_t kit_present;
static bool kit_shown;
static char kit_texts[KIT_TEXTS * 4];
static core_buf_t kit_text;
static char kit_fault_bytes[MOCKUP_FAULT_BYTES];
static core_buf_t kit_fault;
static char kit_out[MOCKUP_KIT_BYTES];
static char kit_copy_bytes[MOCKUP_KIT_BYTES];

static core_str_t kit_str(const char *text) {
    return core_str_from_cstr(text);
}

void mockup_kit_begin(void) {
    static const a2ui_view_caps_t caps = {KIT_COMPONENTS, KIT_PROPS, KIT_DATA, MOCKUP_KIT_BYTES};
    for (uint32_t index = 0; index < 2; index++) {
        a2ui_view_mem_t memory = {kit_storages[index].comps, kit_storages[index].props, kit_storages[index].data, kit_storages[index].text};
        testfit_sure(a2ui_view_init(&kit_surfaces[index], &caps, &memory) == A2UI_VIEW_OK);
    }
    CORE_BUF_START(&kit_text, kit_texts);
    CORE_BUF_START(&kit_fault, kit_fault_bytes);
    kit_file_count = 0;
    kit_shown = false;
}

void mockup_kit_file(const char *name, core_str_t text) {
    kit_files[kit_file_count] = (mockup_file){.name = kit_str(name), .text = text};
    kit_file_count++;
}

void mockup_kit_page(const char *name, const char *components, const char *data) {
    size_t start = core_buf_len(&kit_text);
    core_buf_put_str(&kit_text, kit_str(kit_create));
    core_buf_put_str(&kit_text, kit_str("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"page\",\"components\":["));
    core_buf_put_str(&kit_text, kit_str(components));
    core_buf_put_str(&kit_text, kit_str("]}}\n{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"page\",\"value\":{"));
    core_buf_put_str(&kit_text, kit_str(data));
    core_buf_put_str(&kit_text, kit_str("}}}\n"));
    mockup_kit_file(name, (core_str_t){.ptr = kit_texts + start, .len = core_buf_len(&kit_text) - start});
}

bool mockup_kit_read(void) {
    mockup_files files = {.rows = kit_files, .count = kit_file_count};
    return mockup_read(&kit_set, &files, &kit_room, &kit_fault);
}

bool mockup_kit_one(const char *components, const char *data) {
    mockup_kit_begin();
    mockup_kit_file("about.json", kit_str(mockup_kit_about));
    mockup_kit_page("1/cart.jsonl", components, data);
    return mockup_kit_read();
}

bool mockup_kit_part(const char *component) {
    static char parts[KIT_TEXTS];
    core_buf_t text;
    if (!core_buf_init(&text, parts, sizeof parts)) return false;
    core_buf_put_str(&text, kit_str("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"pay\"]},"));
    core_buf_put_str(&text, kit_str(component));
    return mockup_kit_one(core_buf_cstr(&text), "");
}

const char *mockup_kit_fault(void) {
    return core_buf_cstr(&kit_fault);
}

const mockup_set *mockup_kit_set(void) {
    return &kit_set;
}

mockup_look mockup_kit_look(uint32_t variant, uint32_t screen) {
    return (mockup_look){.set = &kit_set, .room = &kit_room, .variant = variant, .screen = screen};
}

static a2ui_view_rc_t kit_send(uint32_t first, uint32_t last, uint32_t screen) {
    static const char *const children[] = {"", "[\"m1Page\"]", "[\"m2Page\"]", "[\"m3Page\"]"};
    a2ui_view_surface_t *next = &kit_surfaces[1 - kit_present];
    const char *list = first == last ? children[first] : "[\"m1Page\",\"m2Page\"]";
    a2ui_view_rc_t told;
    core_buf_t out;
    a2ui_view_reset(next);
    told = a2ui_view_set_meta(next, kit_str("1.0"), kit_str("wall"), kit_str("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"));
    if (told == A2UI_VIEW_OK) told = a2ui_view_begin_component(next, kit_str("root"), kit_str("Column"));
    if (told == A2UI_VIEW_OK) told = a2ui_view_prop_json(next, &kit_scratch, kit_str("children"), kit_str(list));
    for (uint32_t variant = first; variant <= last && told == A2UI_VIEW_OK; variant++) {
        mockup_look look = mockup_kit_look(variant, screen);
        told = mockup_draw(&look, next, &kit_scratch);
    }
    if (told != A2UI_VIEW_OK || !core_buf_init(&out, kit_out, sizeof kit_out)) return told;
    told = kit_shown ? a2ui_view_emit_diff(&kit_surfaces[kit_present], next, &kit_scratch, &out) : a2ui_view_emit_full(next, &kit_scratch, &out);
    kit_present = 1 - kit_present;
    kit_shown = true;
    return told;
}

a2ui_view_rc_t mockup_kit_show(uint32_t variant, uint32_t screen) {
    return kit_send(variant, variant, screen);
}

a2ui_view_rc_t mockup_kit_show_pair(uint32_t screen) {
    return kit_send(1, 2, screen);
}

const char *mockup_kit_sent(void) {
    return kit_out;
}

const a2ui_view_surface_t *mockup_kit_surface(void) {
    return &kit_surfaces[kit_present];
}

static const char *kit_copy(core_str_t text) {
    memcpy(kit_copy_bytes, text.ptr, text.len);
    kit_copy_bytes[text.len] = '\0';
    return kit_copy_bytes;
}

static const char *kit_find_prop(const a2ui_view_surface_t *surface, const a2ui_view_comp_t *part, const char *key) {
    for (size_t place = 0; place < part->prop_count; place++) {
        const a2ui_view_prop_t *prop = &surface->mem.props[part->prop_start + place];
        if (core_str_eq(prop->key, kit_str(key))) return kit_copy(prop->json);
    }
    return "none";
}

const char *mockup_kit_prop(const char *label, const char *key) {
    const a2ui_view_surface_t *surface = mockup_kit_surface();
    for (size_t index = 0; index < surface->comp_count; index++) {
        if (core_str_eq(surface->mem.comps[index].comp_id, kit_str(label))) return kit_find_prop(surface, &surface->mem.comps[index], key);
    }
    return "no part";
}

const char *mockup_kit_data(const char *path) {
    const a2ui_view_surface_t *surface = mockup_kit_surface();
    for (size_t index = 0; index < surface->data_count; index++) {
        if (core_str_eq(surface->mem.data[index].path, kit_str(path))) return kit_copy(surface->mem.data[index].json);
    }
    return "none";
}
