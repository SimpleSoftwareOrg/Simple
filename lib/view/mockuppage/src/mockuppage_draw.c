#include "lib/view/mockuppage/src/mockuppage_internal.h"

enum { QUOTES_BYTES = sizeof "\"\"" - 1 };

static const char draw_catalog[] = "\"io.github.simplesoftwareorg.jui.mark.v1\"";

typedef struct draw_side {
    const char *side;
    const char *children;
    const char *why;
    const char *why_words;
    const char *layer;
    const char *page;
    const char *label;
    const char *marks;
    const char *action;
} draw_side;

static const draw_side draw_sides[MOCKUP_VARIANTS_MAX] = {
    {.side = "LookSide1", .children = "[\"LookWhy1\",\"LookLayer1\"]", .why = "LookWhy1", .why_words = "{\"@path\":\"/look/why1\"}", .layer = "LookLayer1",
     .page = "\"m1Page\"", .label = "\"Proposal A\"", .marks = "{\"@path\":\"/look/marks1\"}",
     .action = "{\"event\":{\"name\":\"mockuppage.place\",\"context\":{\"place\":{\"@path\":\"/look/place1\"},\"screen\":{\"@path\":\"/look/screen\"}}}}"},
    {.side = "LookSide2", .children = "[\"LookWhy2\",\"LookLayer2\"]", .why = "LookWhy2", .why_words = "{\"@path\":\"/look/why2\"}", .layer = "LookLayer2",
     .page = "\"m2Page\"", .label = "\"Proposal B\"", .marks = "{\"@path\":\"/look/marks2\"}",
     .action = "{\"event\":{\"name\":\"mockuppage.place\",\"context\":{\"place\":{\"@path\":\"/look/place2\"},\"screen\":{\"@path\":\"/look/screen\"}}}}"},
    {.side = "LookSide3", .children = "[\"LookWhy3\",\"LookLayer3\"]", .why = "LookWhy3", .why_words = "{\"@path\":\"/look/why3\"}", .layer = "LookLayer3",
     .page = "\"m3Page\"", .label = "\"Proposal C\"", .marks = "{\"@path\":\"/look/marks3\"}",
     .action = "{\"event\":{\"name\":\"mockuppage.place\",\"context\":{\"place\":{\"@path\":\"/look/place3\"},\"screen\":{\"@path\":\"/look/screen\"}}}}"}};

static const char *const draw_places[MOCKUP_VARIANTS_MAX] = {"{\"@path\":\"/look/place1\"}", "{\"@path\":\"/look/place2\"}", "{\"@path\":\"/look/place3\"}"};

void mockuppage_begin_part(mockuppage_pen *pen, core_str_t label, const char *type) {
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_begin_component(pen->out, label, mockuppage_str(type));
}

void mockuppage_prop(mockuppage_pen *pen, const char *key, core_str_t json) {
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_prop_json(pen->out, pen->scratch, mockuppage_str(key), json);
}

json_writer_t *mockuppage_open_json(mockuppage_pen *pen) {
    char *json = pen->page->sheet->json;
    if (!core_buf_init(&pen->json, json, MOCKUPPAGE_JSON_BYTES) || !json_w_init(&pen->writer, &pen->json)) pen->fault = A2UI_VIEW_OVERFLOW;
    return &pen->writer;
}

void mockuppage_set_data(mockuppage_pen *pen, core_str_t path) {
    if (pen->fault == A2UI_VIEW_OK && !json_w_done(&pen->writer)) pen->fault = A2UI_VIEW_OVERFLOW;
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_set_data_json(pen->out, pen->scratch, path, core_buf_str(&pen->json));
}

static void draw_put(mockuppage_pen *pen, const char *key, const char *json) {
    mockuppage_prop(pen, key, mockuppage_str(json));
}

static void draw_one_side(mockuppage_pen *pen, uint32_t variant) {
    const draw_side *side = &draw_sides[variant - 1];
    mockuppage_begin_part(pen, mockuppage_str(side->side), "Column");
    draw_put(pen, "children", side->children);
    mockuppage_begin_part(pen, mockuppage_str(side->why), "Text");
    draw_put(pen, "text", side->why_words);
    draw_put(pen, "variant", "\"caption\"");
    mockuppage_begin_part(pen, mockuppage_str(side->layer), "MarkLayer");
    draw_put(pen, "@catalogId", draw_catalog);
    draw_put(pen, "child", side->page);
    draw_put(pen, "label", side->label);
    draw_put(pen, "width", "{\"@path\":\"/look/width\"}");
    if (pen->page->state->agreed != 0) return;
    draw_put(pen, "on", "{\"@path\":\"/look/on\"}");
    draw_put(pen, "marks", side->marks);
    draw_put(pen, "place", draw_places[variant - 1]);
    draw_put(pen, "action", side->action);
}

static void draw_names(mockuppage_pen *pen, const char *key, bool sides) {
    const mockuppage_state *state = pen->page->state;
    json_writer_t *writer = mockuppage_open_json(pen);
    json_w_begin_array(writer);
    for (uint32_t variant = 1; variant <= MOCKUP_VARIANTS_MAX; variant++) {
        const draw_side *side = &draw_sides[variant - 1];
        core_str_t label = mockuppage_str(side->label);
        core_str_t words = {.ptr = label.ptr + 1, .len = label.len - QUOTES_BYTES};
        if (mockuppage_shows(state, variant)) json_w_string(writer, sides ? mockuppage_str(side->side) : words);
    }
    json_w_end_array(writer);
    if (!json_w_done(writer)) pen->fault = A2UI_VIEW_OVERFLOW;
    mockuppage_prop(pen, key, core_buf_str(&pen->json));
}

static void draw_shown(mockuppage_pen *pen) {
    bool pair = pen->page->state->second != 0;
    mockuppage_begin_part(pen, mockuppage_str("LookShown"), pair ? "Compare" : "Column");
    if (pair) draw_put(pen, "@catalogId", draw_catalog);
    draw_names(pen, "children", true);
    if (!pair) return;
    draw_names(pen, "labels", false);
    draw_put(pen, "label", "\"The proposals\"");
}

static void draw_frame(mockuppage_pen *pen) {
    static const char asks[] = "[\"LookAsked\",\"LookProposals\",\"LookSizes\",\"LookMark\",\"LookNotes\",\"LookShown\",\"LookField\",\"LookRemarks\"]";
    bool agreed = pen->page->state->agreed != 0;
    const char *label = "";
    mockuppage_begin_part(pen, mockuppage_str("LookPage"), "Column");
    draw_put(pen, "children", agreed ? "[\"LookAsked\",\"LookProposals\",\"LookSizes\",\"LookNotes\",\"LookShown\"]" : asks);
    draw_put(pen, "weight", "1");
    for (size_t index = 0;; index++) {
        const mockuppage_part *part = mockuppage_part_at(index);
        if (part == NULL) break;
        if (agreed && part->asks) continue;
        if (!mockuppage_is(mockuppage_str(label), part->label)) mockuppage_begin_part(pen, mockuppage_str(part->label), part->type);
        label = part->label;
        draw_put(pen, part->key, part->json);
    }
}

static bool draw_sound(const mockuppage_page *page) {
    const mockuppage_state *state = page->state;
    if (state->variant == 0 || state->variant > page->eyes.set->variant_count || state->screen >= page->eyes.set->screen_count) return false;
    if (state->second > page->eyes.set->variant_count) return false;
    return state->agreed != 0 || (page->bar != NULL && page->answers != NULL);
}

static void draw_mockup(mockuppage_pen *pen, uint32_t variant) {
    const mockuppage_page *page = pen->page;
    const mockup_look look = {.set = page->eyes.set, .room = page->eyes.room, .variant = variant, .screen = page->state->screen};
    draw_one_side(pen, variant);
    if (pen->fault == A2UI_VIEW_OK) pen->fault = mockup_draw(&look, pen->out, pen->scratch);
}

a2ui_view_rc_t mockuppage_draw(const mockuppage_page *page, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch) {
    mockuppage_pen pen = {.page = page, .out = out, .scratch = scratch};
    if (!draw_sound(page)) return A2UI_VIEW_BAD_ARG;
    draw_frame(&pen);
    draw_shown(&pen);
    mockuppage_draw_data(&pen);
    for (uint32_t variant = 1; variant <= MOCKUP_VARIANTS_MAX; variant++) {
        if (mockuppage_shows(page->state, variant)) draw_mockup(&pen, variant);
    }
    if (pen.fault != A2UI_VIEW_OK || page->state->agreed != 0) return pen.fault;
    page->answers->out = out;
    page->answers->scratch = scratch;
    return answerbar_draw(page->bar, page->decision, page->answers);
}
