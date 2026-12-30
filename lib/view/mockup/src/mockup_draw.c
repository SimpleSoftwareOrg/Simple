#include "lib/view/mockup/src/mockup_internal.h"

static bool draw_open(const mockup_look *look, mockup_work *work) {
    const mockup_set *set = look->set;
    if (look->variant == 0 || look->variant > set->variant_count || look->screen >= set->screen_count) return false;
    *work = (mockup_work){.room = look->room, .variant = look->variant, .screen = mockup_str(set->screens[look->screen])};
    return mockup_load(work, set->pages[look->variant - 1][look->screen]) && mockup_link(work);
}

static void draw_words(mockup_work *work, const char *start, const char *end) {
    core_buf_t *words = &work->room->words;
    CORE_BUF_START(words, work->room->words_bytes);
    core_buf_put_str(words, mockup_str(start));
    core_buf_put_u64(words, work->variant);
    core_buf_put_str(words, mockup_str(end));
}

static core_str_t draw_name(mockup_work *work, const char *start, const char *end) {
    draw_words(work, start, end);
    return core_buf_str(&work->room->words);
}

static a2ui_view_rc_t draw_page_part(mockup_work *work) {
    a2ui_view_surface_t *surface = work->surface;
    a2ui_view_rc_t told = a2ui_view_begin_component(surface, draw_name(work, "m", "Page"), mockup_str("Column"));
    core_buf_t *json = &work->room->json;
    CORE_BUF_START(json, work->room->json_bytes);
    core_buf_put_str(json, mockup_str("[\"m"));
    core_buf_put_u64(json, work->variant);
    core_buf_put_str(json, mockup_str("Line\",\"m"));
    core_buf_put_u64(json, work->variant);
    core_buf_put_str(json, mockup_str("_root\"]"));
    if (told == A2UI_VIEW_OK) told = a2ui_view_prop_json(surface, work->scratch, mockup_str("children"), core_buf_str(json));
    if (told == A2UI_VIEW_OK) told = a2ui_view_prop_json(surface, work->scratch, mockup_str("weight"), mockup_str("1"));
    return told;
}

static a2ui_view_rc_t draw_line_part(mockup_work *work) {
    a2ui_view_surface_t *surface = work->surface;
    a2ui_view_rc_t told = a2ui_view_begin_component(surface, draw_name(work, "m", "Line"), mockup_str("Text"));
    if (told == A2UI_VIEW_OK) told = a2ui_view_prop_str(surface, work->scratch, mockup_str("text"), mockup_str("Mockup, invented data"));
    if (told == A2UI_VIEW_OK) told = a2ui_view_prop_str(surface, work->scratch, mockup_str("variant"), mockup_str("caption"));
    return told;
}

static a2ui_view_rc_t draw_datum(mockup_work *work, const mockup_datum *datum) {
    mockup_room *room = work->room;
    core_str_t path;
    draw_words(work, "/m", "/");
    core_buf_put_str(&room->words, datum->name);
    path = core_buf_str(&room->words);
    CORE_BUF_START(&room->json, room->json_bytes);
    if (!json_write(&room->json, datum->json)) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_set_data_json(work->surface, work->scratch, path, core_buf_str(&room->json));
}

static a2ui_view_rc_t draw_all(mockup_work *work) {
    const mockup_page *page = &work->room->page;
    a2ui_view_rc_t told = draw_page_part(work);
    if (told == A2UI_VIEW_OK) told = draw_line_part(work);
    for (uint32_t index = 0; index < page->node_count && told == A2UI_VIEW_OK; index++) {
        if (!mockup_put_node(work, index)) told = work->told == A2UI_VIEW_OK ? A2UI_VIEW_BAD_ARG : work->told;
    }
    for (uint32_t index = 0; index < page->data_count && told == A2UI_VIEW_OK; index++) told = draw_datum(work, &page->data[index]);
    return told;
}

a2ui_view_rc_t mockup_draw(const mockup_look *look, a2ui_view_surface_t *surface, a2ui_view_scratch_t *scratch) {
    mockup_work work;
    if (surface == NULL || scratch == NULL || !mockup_is(surface->catalog_id, mockup_catalogs[0])) return A2UI_VIEW_BAD_ARG;
    if (!draw_open(look, &work)) return A2UI_VIEW_BAD_ARG;
    work.surface = surface;
    work.scratch = scratch;
    return draw_all(&work);
}

static core_str_t draw_label(const mockup_page *page, const mockup_node *node) {
    static const char *const keys[] = {"label", "title", "text", "message"};
    uint32_t child = mockup_find(page, mockup_member(node->json, "child"));
    core_str_t label = {0};
    for (uint32_t index = 0; index < sizeof keys / sizeof *keys && label.len == 0; index++) label = mockup_member(node->json, keys[index]);
    if (label.len == 0 && child < page->node_count) label = mockup_member(page->nodes[child].json, "text");
    return label;
}

bool mockup_parents(const mockup_look *look, core_str_t part, mockup_parts *parts) {
    mockup_work work;
    const mockup_page *page = &look->room->page;
    uint32_t place;
    *parts = (mockup_parts){0};
    if (!draw_open(look, &work)) return false;
    place = mockup_find(page, part) + 1;
    if (place > page->node_count) return false;
    while (place != 0 && parts->count < MOCKUP_AROUND_MAX) {
        const mockup_node *node = &page->nodes[place - 1];
        parts->rows[parts->count] = (mockup_part){.name = node->name, .kind = mockup_str(mockup_components[node->component].name),
                                                  .label = draw_label(page, node)};
        parts->count++;
        place = node->parent;
    }
    return true;
}
