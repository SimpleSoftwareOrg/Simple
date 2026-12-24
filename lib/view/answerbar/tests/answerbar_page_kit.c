#include "lib/view/answerbar/tests/answerbar_page_kit.h"

#include <string.h>

static answerbar_sheet page_sheet;
static a2ui_view_scratch_t page_scratch;
static a2ui_scratch_t page_wire;
static a2ui_in_event_t page_event;
static char page_text[ANSWERBAR_PAGE_BYTES];
static char page_value[ANSWERBAR_PAGE_VALUE];

static core_str_t page_str(const char *text) {
    return core_str_from_cstr(text);
}

static bool page_begin(answerbar_page *page) {
    a2ui_view_caps_t caps = {.component_cap = sizeof page->comps / sizeof *page->comps,
                             .prop_cap = sizeof page->props / sizeof *page->props,
                             .data_cap = sizeof page->data / sizeof *page->data,
                             .text_cap = sizeof page->text};
    a2ui_view_mem_t room = {.comps = page->comps, .props = page->props, .data = page->data, .text = page->text};
    core_str_t children[] = {page_str("above"), page_str("answerbar")};
    a2ui_view_surface_t *out = &page->surface;
    bool good = a2ui_view_init(out, &caps, &room) == A2UI_VIEW_OK;
    good = good && a2ui_view_set_meta(out, page_str("1.0"), page_str("main"),
                                      page_str("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json")) == A2UI_VIEW_OK;
    good = good && a2ui_view_begin_component(out, page_str("root"), page_str("Column")) == A2UI_VIEW_OK;
    good = good && a2ui_view_prop_children(out, &page_scratch, children, 2) == A2UI_VIEW_OK;
    good = good && a2ui_view_begin_component(out, page_str("above"), page_str("Text")) == A2UI_VIEW_OK;
    return good && a2ui_view_prop_str(out, &page_scratch, page_str("text"), page_str("What this is about")) == A2UI_VIEW_OK;
}

a2ui_view_rc_t answerbar_page_draw(answerbar_page *page, const answerbar_bar *bar, const answerbar_decision *decision) {
    if (!page_begin(page)) return A2UI_VIEW_OVERFLOW;
    page_sheet.out = &page->surface;
    page_sheet.scratch = &page_scratch;
    return answerbar_draw(bar, decision, &page_sheet);
}

bool answerbar_page_kit(answerbar_page *page, const answerbar_kit *kit) {
    return answerbar_page_draw(page, &kit->bar, &kit->decision) == A2UI_VIEW_OK;
}

const char *answerbar_page_data(const answerbar_page *page, const char *path) {
    page_value[0] = '\0';
    for (size_t index = 0; index < page->surface.data_count; index++) {
        const a2ui_view_data_t *entry = &page->data[index];
        if (!core_str_eq(entry->path, page_str(path)) || entry->json.len >= sizeof page_value) continue;
        memcpy(page_value, entry->json.ptr, entry->json.len);
        page_value[entry->json.len] = '\0';
    }
    return page_value;
}

bool answerbar_page_says(const answerbar_page *page, const char *path, const char *words) {
    return strstr(answerbar_page_data(page, path), words) != NULL;
}

static const char *page_emit(const answerbar_page *before, const answerbar_page *after) {
    core_buf_t out;
    a2ui_view_rc_t told = A2UI_VIEW_BAD_ARG;
    if (!core_buf_init(&out, page_text, sizeof page_text)) return "no room";
    if (before == NULL) told = a2ui_view_emit_full(&after->surface, &page_scratch, &out);
    if (before != NULL) told = a2ui_view_emit_diff(&before->surface, &after->surface, &page_scratch, &out);
    return told == A2UI_VIEW_OK ? core_buf_cstr(&out) : "not written";
}

const char *answerbar_page_full(const answerbar_page *page) {
    return page_emit(NULL, page);
}

const char *answerbar_page_change(const answerbar_page *before, const answerbar_page *after) {
    return page_emit(before, after);
}

bool answerbar_page_anywhere(const answerbar_page *page, const char *words) {
    return strstr(page_emit(NULL, page), words) != NULL;
}

bool answerbar_page_press(const char *line, answerbar_press *press) {
    memset(&page_event, 0, sizeof page_event);
    if (!a2ui_decode_line(&page_wire, page_str(line), &page_event)) return false;
    return answerbar_read(&page_event, page_str(line), press);
}
