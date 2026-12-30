#include "lib/sim/testfit/testfit.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

#include <string.h>

enum { KIT_COMPONENTS = 480, KIT_PROPS = 4096, KIT_DATA = 256, KIT_TEXTS = 262144 };

typedef struct kit_storage {
    a2ui_view_comp_t comps[KIT_COMPONENTS];
    a2ui_view_prop_t props[KIT_PROPS];
    a2ui_view_data_t data[KIT_DATA];
    char text[MOCKUPPAGE_KIT_BYTES];
} kit_storage;

static const char kit_catalog[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static mockuppage_kit kit;
static mockup_room kit_room;
static mockup_parts kit_found;
static char kit_texts[KIT_TEXTS];
static core_buf_t kit_text;
static answerbar_sheet kit_answers;
static mockuppage_sheet kit_sheet;
static kit_storage kit_storages[2];
static a2ui_view_surface_t kit_surfaces[2];
static a2ui_view_scratch_t kit_scratch;
static char kit_sent[MOCKUPPAGE_KIT_BYTES];
static uint32_t kit_present;
static bool kit_shown;

static core_str_t kit_str(const char *text) {
    return core_str_from_cstr(text);
}

static void kit_put(const char *text) {
    core_buf_put_str(&kit_text, kit_str(text));
}

static void kit_fresh(void) {
    static const a2ui_view_caps_t caps = {KIT_COMPONENTS, KIT_PROPS, KIT_DATA, MOCKUPPAGE_KIT_BYTES};
    memset(&kit, 0, sizeof kit);
    for (uint32_t index = 0; index < 2; index++) {
        a2ui_view_mem_t memory = {kit_storages[index].comps, kit_storages[index].props, kit_storages[index].data, kit_storages[index].text};
        testfit_sure(a2ui_view_init(&kit_surfaces[index], &caps, &memory) == A2UI_VIEW_OK);
    }
    CORE_BUF_START(&kit_text, kit_texts);
    kit.files.rows = kit.rows;
    kit.eyes = (mockuppage_eyes){.set = &kit.set, .room = &kit_room, .found = &kit_found};
    kit.opening = (mockuppage_opening){.set = &kit.set, .files = &kit.files, .window = MOCKUPPAGE_KIT_WINDOW};
    kit_shown = false;
}

mockuppage_kit *mockuppage_kit_new(void) {
    kit_fresh();
    return &kit;
}

mockuppage_kit *mockuppage_kit_now(void) {
    return &kit;
}

void mockuppage_kit_file(const char *name, const char *text) {
    if (kit.files.count == MOCKUP_FILES_MAX) return;
    kit.rows[kit.files.count] = (mockup_file){.name = kit_str(name), .text = kit_str(text)};
    kit.files.count++;
}

static void kit_components(uint32_t texts) {
    kit_put("{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    for (uint32_t index = 0; index < texts; index++) {
        kit_put(index == 0 ? "\"t" : ",\"t");
        core_buf_put_u64(&kit_text, index);
        kit_put("\"");
    }
    kit_put("]}");
    for (uint32_t index = 0; index < texts; index++) {
        kit_put(",{\"id\":\"t");
        core_buf_put_u64(&kit_text, index);
        kit_put("\",\"component\":\"Text\",\"text\":\"a\"}");
    }
}

void mockuppage_kit_page(const char *name, uint32_t texts) {
    size_t start = core_buf_len(&kit_text);
    kit_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"page\",\"catalogId\":\"");
    kit_put(kit_catalog);
    kit_put("\"}}\n{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"page\",\"components\":[");
    kit_components(texts);
    kit_put("]}}\n");
    core_buf_put_char(&kit_text, '\0');
    mockuppage_kit_file(name, kit_texts + start);
}

bool mockuppage_kit_begin(void) {
    static char bytes[MOCKUP_FAULT_BYTES];
    core_buf_t fault;
    return core_buf_init(&fault, bytes, sizeof bytes) && mockup_read(&kit.set, &kit.files, &kit_room, &fault) &&
           mockuppage_begin(&kit.state, &kit.opening);
}

bool mockuppage_kit_many(const uint32_t *texts, uint32_t variants) {
    static const char *const names[MOCKUP_VARIANTS_MAX] = {"1/one.jsonl", "2/one.jsonl", "3/one.jsonl"};
    static const char *const abouts[MOCKUP_VARIANTS_MAX] = {
        "{\"title\":\"Many\",\"why\":{\"1\":\"a\"}}", "{\"title\":\"Many\",\"why\":{\"1\":\"a\",\"2\":\"b\"}}",
        "{\"title\":\"Many\",\"why\":{\"1\":\"a\",\"2\":\"b\",\"3\":\"c\"}}"};
    kit_fresh();
    mockuppage_kit_file("about.json", abouts[variants - 1]);
    for (uint32_t index = 0; index < variants; index++) mockuppage_kit_page(names[index], texts[index]);
    mockuppage_kit_ask(17);
    return mockuppage_kit_begin();
}

static answerbar_moment kit_moment(uint32_t seed) {
    answerbar_moment moment = {.person = 7, .now = MOCKUPPAGE_KIT_START + kit.after};
    memset(moment.fresh.bytes, (int)seed, sizeof moment.fresh.bytes);
    memcpy(moment.newest, kit.decision.shown, sizeof moment.newest);
    return moment;
}

void mockuppage_kit_ask(uint32_t seed) {
    static const answerbar_answer answers[] = {{.kind = ANSWERBAR_YES, .action = 41}, {.kind = ANSWERBAR_YES, .action = 42},
                                               {.kind = ANSWERBAR_BACK, .action = 43}, {.kind = ANSWERBAR_ASK, .action = 44}};
    static const char *const words[] = {"Take A", "Take B", "Send back", "Ask"};
    static const char *const follows[] = {"One button is built.", "The sum and the button are built.", "New proposals come.",
                                          "Your question goes to the agent."};
    answerbar_moment moment;
    kit.decision = (answerbar_decision){.work = 7, .count = 4, .remarks = mockuppage_new_remarks(&kit.state), .silence = kit_str("it waits for you.")};
    memset(kit.decision.shown, (int)seed, sizeof kit.decision.shown);
    for (uint32_t index = 0; index < kit.decision.count; index++) {
        kit.decision.answers[index] = answers[index];
        kit.decision.answers[index].words = kit_str(words[index]);
        kit.decision.answers[index].follows = kit_str(follows[index]);
    }
    moment = kit_moment(seed);
    if (kit.bar.book == NULL) answerbar_init(&kit.bar, &kit.book);
    testfit_sure(answerbar_show(&kit.bar, &kit.decision, &moment));
}

bool mockuppage_kit_answer(uint32_t slot, uint64_t after, bool gives) {
    answerbar_press press = {.number = kit.bar.number, .slot = slot, .remarks = kit.bar.remarks, .gives = gives};
    answerbar_moment moment;
    kit.after += after;
    moment = kit_moment(1);
    if (answerbar_take(&kit.bar, &press, &moment, &kit.given) != (gives ? ANSWERBAR_GIVEN : ANSWERBAR_CHOSEN)) return false;
    return !gives || answerbar_stored(&kit.bar, &kit.given.number, true, &moment) == ANSWERBAR_GIVEN;
}

static mockuppage_told kit_take(const mockuppage_press *press) {
    answerbar_moment moment = kit_moment(1);
    mockuppage_told told = mockuppage_take(&kit.state, &kit.eyes, press);
    kit.decision.remarks = mockuppage_new_remarks(&kit.state);
    if (kit.bar.book != NULL) testfit_sure(answerbar_show(&kit.bar, &kit.decision, &moment));
    return told;
}

mockuppage_told mockuppage_kit_look(const char *view) {
    mockuppage_press press = {.kind = MOCKUPPAGE_PRESS_LOOK, .view = kit_str(view)};
    return kit_take(&press);
}

mockuppage_told mockuppage_kit_tap(const char *part) {
    mockuppage_press press = {.kind = MOCKUPPAGE_PRESS_TAP, .source = kit_str(part), .screen = kit_str(kit.set.screens[kit.state.screen])};
    return kit_take(&press);
}

mockuppage_told mockuppage_kit_place(const char *part, uint32_t across, uint32_t down) {
    mockuppage_press press = {.kind = MOCKUPPAGE_PRESS_PLACE, .source = kit_str(part), .screen = kit_str(kit.set.screens[kit.state.screen])};
    press.place = (marks_place){.across = across, .down = down};
    return kit_take(&press);
}

mockuppage_told mockuppage_kit_keep(const char *text) {
    mockuppage_press press = {.kind = MOCKUPPAGE_PRESS_KEEP, .text = kit_str(text), .number = kit.state.next};
    return kit_take(&press);
}

mockuppage_told mockuppage_kit_take(mockuppage_pressed kind, uint32_t number) {
    mockuppage_press press = {.kind = kind, .number = number};
    return kit_take(&press);
}

static a2ui_view_rc_t kit_draw(a2ui_view_surface_t *next) {
    const mockuppage_page page = {.eyes = kit.eyes, .state = &kit.state, .bar = &kit.bar, .decision = &kit.decision, .answers = &kit_answers,
                                  .sheet = &kit_sheet, .asked = kit_str("Let guests pay at the bar")};
    const char *children = kit.state.agreed == 0 ? "[\"LookPage\",\"answerbar\"]" : "[\"LookPage\"]";
    a2ui_view_rc_t fault;
    a2ui_view_reset(next);
    fault = a2ui_view_set_meta(next, kit_str("1.0"), kit_str("wall"), kit_str(kit_catalog));
    if (fault == A2UI_VIEW_OK) fault = a2ui_view_begin_component(next, kit_str("root"), kit_str("Column"));
    if (fault == A2UI_VIEW_OK) fault = a2ui_view_prop_json(next, &kit_scratch, kit_str("children"), kit_str(children));
    return fault == A2UI_VIEW_OK ? mockuppage_draw(&page, next, &kit_scratch) : fault;
}

a2ui_view_rc_t mockuppage_kit_show(void) {
    a2ui_view_surface_t *next = &kit_surfaces[1 - kit_present];
    a2ui_view_rc_t fault = kit_draw(next);
    core_buf_t out;
    if (fault != A2UI_VIEW_OK || !core_buf_init(&out, kit_sent, sizeof kit_sent)) return fault;
    fault = kit_shown ? a2ui_view_emit_diff(&kit_surfaces[kit_present], next, &kit_scratch, &out) : a2ui_view_emit_full(next, &kit_scratch, &out);
    if (fault != A2UI_VIEW_OK) return fault;
    kit_present = 1 - kit_present;
    kit_shown = true;
    return A2UI_VIEW_OK;
}

const char *mockuppage_kit_sent(void) {
    return kit_sent;
}

size_t mockuppage_kit_parts(void) {
    return kit_surfaces[kit_present].comp_count;
}

static const char *kit_copy(core_str_t text) {
    static char bytes[MOCKUPPAGE_JSON_BYTES];
    if (text.len >= sizeof bytes) return "too long";
    memcpy(bytes, text.ptr, text.len);
    bytes[text.len] = '\0';
    return bytes;
}

static const a2ui_view_comp_t *kit_find(const char *label) {
    const a2ui_view_surface_t *surface = &kit_surfaces[kit_present];
    for (size_t index = 0; index < surface->comp_count; index++) {
        if (core_str_eq(surface->mem.comps[index].comp_id, kit_str(label))) return &surface->mem.comps[index];
    }
    return NULL;
}

const char *mockuppage_kit_kind(const char *label) {
    const a2ui_view_comp_t *part = kit_find(label);
    return part == NULL ? "none" : kit_copy(part->type);
}

const char *mockuppage_kit_prop(const char *label, const char *key) {
    const a2ui_view_comp_t *part = kit_find(label);
    for (size_t place = 0; part != NULL && place < part->prop_count; place++) {
        const a2ui_view_prop_t *prop = &kit_surfaces[kit_present].mem.props[part->prop_start + place];
        if (core_str_eq(prop->key, kit_str(key))) return kit_copy(prop->json);
    }
    return "none";
}

const char *mockuppage_kit_data(const char *path) {
    const a2ui_view_surface_t *surface = &kit_surfaces[kit_present];
    for (size_t index = 0; index < surface->data_count; index++) {
        if (core_str_eq(surface->mem.data[index].path, kit_str(path))) return kit_copy(surface->mem.data[index].json);
    }
    return "none";
}

bool mockuppage_kit_can_be_sent_anew(void) {
    static char anew[MOCKUPPAGE_KIT_BYTES];
    core_buf_t out;
    return core_buf_init(&out, anew, sizeof anew) && a2ui_view_emit_full(&kit_surfaces[kit_present], &kit_scratch, &out) == A2UI_VIEW_OK;
}
