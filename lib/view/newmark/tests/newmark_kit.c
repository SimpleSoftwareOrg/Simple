#include "lib/sim/testfit/testfit.h"
#include "lib/view/newmark/tests/newmark_kit.h"

#include <string.h>

enum { KIT_OWN = 24, KIT_PAGE = 65536, KIT_LINE = A2UI_MAX_INBOUND_LINE, KIT_SIGN = 64 };

static newmark_kit kit_state;
static newmark_sheet kit_sheet;
static a2ui_view_comp_t kit_comps[NEWMARK_COMPONENTS + KIT_OWN];
static a2ui_view_prop_t kit_props[NEWMARK_PROPS + 2 * KIT_OWN];
static a2ui_view_data_t kit_data[NEWMARK_DATA];
static char kit_text[NEWMARK_TEXT + 4096];
static a2ui_view_surface_t kit_surface;
static a2ui_view_scratch_t kit_scratch;
static char kit_page[KIT_PAGE];
static a2ui_scratch_t kit_wire;
static a2ui_in_event_t kit_event;
static newmark_press kit_typed;
static char kit_line[KIT_LINE];
static char kit_context[KIT_LINE];

static core_str_t kit_str(const char *text) {
    return core_str_from_cstr(text);
}

void newmark_kit_add(newmark_kit *kit, uint64_t question, const char *says, const char *place) {
    newmark_change *change = &kit->changes[kit->marks.change_count];
    kit->marks.change_count++;
    *change = (newmark_change){.question = question, .release = 412, .person = NEWMARK_KIT_ASH, .says = kit_str(says), .reach = 10, .reach_of = 100};
    memset(change->shown, 0x11, sizeof change->shown);
    if (place[0] == '\0') return;
    change->places[0] = kit_str(place);
    change->place_count = 1;
}

newmark_kit *newmark_kit_start(void) {
    newmark_kit *kit = &kit_state;
    memset(kit, 0, sizeof *kit);
    kit->marks = (newmark_marks){.person = NEWMARK_KIT_ASH, .changes = kit->changes, .drawn = kit->drawn, .drawn_count = 2};
    kit->drawn[0] = kit_str("search");
    kit->drawn[1] = kit_str("runs");
    newmark_kit_add(kit, NEWMARK_KIT_QUESTION, "Search by place", "search");
    answerbar_init(&kit->bar, &kit->book);
    return kit;
}

static void kit_push(core_str_t names[], uint32_t *count, core_str_t name) {
    names[*count] = name;
    *count += 1;
}

static bool kit_root(const newmark_kit *kit, core_str_t names[], char rooms[][KIT_SIGN]) {
    uint32_t count = 0;
    if (newmark_any(&kit->marks)) kit_push(names, &count, kit_str("newmark"));
    kit_push(names, &count, kit_str("title"));
    for (uint32_t index = 0; index < kit->marks.drawn_count; index++) {
        core_buf_t name;
        if (!newmark_has(&kit->marks, kit->drawn[index]) || !core_buf_init(&name, rooms[index], KIT_SIGN)) continue;
        core_buf_put_str(&name, kit->drawn[index]);
        core_buf_put_str(&name, kit_str("C_new"));
        kit_push(names, &count, core_buf_str(&name));
    }
    return a2ui_view_begin_component(&kit_surface, kit_str("root"), kit_str("Column")) == A2UI_VIEW_OK &&
           a2ui_view_prop_children(&kit_surface, &kit_scratch, names, count) == A2UI_VIEW_OK &&
           a2ui_view_begin_component(&kit_surface, kit_str("title"), kit_str("Text")) == A2UI_VIEW_OK &&
           a2ui_view_prop_str(&kit_surface, &kit_scratch, kit_str("text"), kit_str("Runs")) == A2UI_VIEW_OK;
}

static bool kit_begin(void) {
    static const a2ui_view_caps_t caps = {sizeof kit_comps / sizeof *kit_comps, sizeof kit_props / sizeof *kit_props, NEWMARK_DATA, sizeof kit_text};
    const a2ui_view_mem_t room = {kit_comps, kit_props, kit_data, kit_text};
    kit_sheet.out = &kit_surface;
    kit_sheet.scratch = &kit_scratch;
    return a2ui_view_init(&kit_surface, &caps, &room) == A2UI_VIEW_OK &&
           a2ui_view_set_meta(&kit_surface, kit_str("1.0"), kit_str("main"), kit_str("basic")) == A2UI_VIEW_OK;
}

static const char *kit_refused(const newmark_kit *kit) {
    static char rooms[NEWMARK_PLACES_MAX][KIT_SIGN];
    core_str_t names[NEWMARK_PLACES_MAX + 2];
    core_buf_t out;
    memset(rooms, 0, sizeof rooms);
    if (!kit_begin() || !kit_root(kit, names, rooms)) return "not begun";
    for (uint32_t index = 0; index < kit->marks.drawn_count; index++) {
        if (newmark_sign(&kit->marks, kit->drawn[index], rooms[index], &kit_sheet) != A2UI_VIEW_OK) return "no sign";
    }
    if (newmark_line(&kit->marks, &kit->view, &kit_sheet) != A2UI_VIEW_OK) return "no line";
    if (!core_buf_init(&out, kit_page, sizeof kit_page)) return "no room";
    return a2ui_view_emit_full(&kit_surface, &kit_scratch, &out) == A2UI_VIEW_OK ? NULL : "not written";
}

const char *newmark_kit_page(const newmark_kit *kit) {
    const char *refused = kit_refused(kit);
    return refused == NULL ? kit_page : refused;
}

const a2ui_view_surface_t *newmark_kit_surface(const newmark_kit *kit) {
    testfit_sure(kit_refused(kit) == NULL);
    return &kit_surface;
}

bool newmark_kit_says(const newmark_kit *kit, const char *words) {
    return strstr(newmark_kit_page(kit), words) != NULL;
}

const char *newmark_kit_data(const newmark_kit *kit, const char *path) {
    static char value[NEWMARK_JSON_MAX];
    testfit_sure(kit_refused(kit) == NULL);
    for (size_t index = 0; index < kit_surface.data_count; index++) {
        const a2ui_view_data_t *entry = &kit_data[index];
        if (!core_str_eq(entry->path, kit_str(path)) || entry->json.len >= sizeof value) continue;
        memcpy(value, entry->json.ptr, entry->json.len);
        value[entry->json.len] = '\0';
        return value;
    }
    return "none";
}

newmark_told newmark_kit_press(newmark_kit *kit, const char *name, const char *context) {
    core_buf_t line;
    if (!core_buf_init(&line, kit_line, sizeof kit_line)) return NEWMARK_NOTHING;
    core_buf_put_str(&line, kit_str("{\"version\":\"1.0\",\"action\":{\"name\":\""));
    core_buf_put_str(&line, kit_str(name));
    core_buf_put_str(&line, kit_str("\",\"surfaceId\":\"main\",\"sourceComponentId\":\"searchC_new\",\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":"));
    core_buf_put_str(&line, kit_str(context));
    core_buf_put_str(&line, kit_str("}}"));
    if (core_buf_overflow(&line) || !a2ui_decode_line(&kit_wire, core_buf_str(&line), &kit_event)) return NEWMARK_NOTHING;
    if (!newmark_read(&kit_event, core_buf_str(&line), &kit_typed)) return NEWMARK_NOTHING;
    return newmark_take(&kit->view, &kit->marks, &kit_typed);
}

newmark_told newmark_kit_open(newmark_kit *kit) {
    return newmark_kit_press(kit, "newmark.open", "{\"question\":\"77\"}");
}

newmark_told newmark_kit_keep(newmark_kit *kit, const char *text) {
    core_buf_t line;
    if (!core_buf_init(&line, kit_context, sizeof kit_context)) return NEWMARK_NOTHING;
    core_buf_put_str(&line, kit_str("{\"question\":\"77\",\"text\":\""));
    core_buf_put_str(&line, kit_str(text));
    core_buf_put_str(&line, kit_str("\"}"));
    return core_buf_overflow(&line) ? NEWMARK_NOTHING : newmark_kit_press(kit, "newmark.keep", core_buf_cstr(&line));
}

static answerbar_moment kit_moment(newmark_kit *kit, uint64_t after) {
    answerbar_moment moment = {.person = kit->marks.person, .now = NEWMARK_KIT_START + after};
    kit->seed++;
    memcpy(moment.fresh.bytes, &kit->seed, sizeof kit->seed);
    memcpy(moment.newest, kit->changes[0].shown, sizeof moment.newest);
    return moment;
}

bool newmark_kit_show(newmark_kit *kit, uint64_t after) {
    answerbar_moment moment = kit_moment(kit, after);
    if (newmark_decision(&kit->marks, &kit->view, &kit->asked)) return answerbar_show(&kit->bar, &kit->asked.decision, &moment);
    if (!kit->marks.busy) answerbar_close(&kit->bar, &moment);
    return false;
}

answerbar_told newmark_kit_bar(newmark_kit *kit, uint32_t slot, bool gives, uint64_t after) {
    answerbar_moment moment = kit_moment(kit, after);
    kit->given = (answerbar_given){0};
    if (kit->marks.busy) return ANSWERBAR_NOTHING;
    answerbar_press press = {.number = kit->bar.number, .slot = slot, .remarks = kit->bar.remarks, .gives = gives};
    return answerbar_take(&kit->bar, &press, &moment, &kit->given);
}

newmark_told newmark_kit_answer(newmark_kit *kit) {
    return newmark_answer(&kit->view, &kit->marks, &kit->given, &kit->record);
}

bool newmark_kit_no_record(const newmark_kit *kit) {
    static const uint8_t none[SCREENASKS_HASH_BYTES];
    const newmark_record *record = &kit->record;
    return record->question == 0 && record->person == 0 && record->answer == 0 && memcmp(record->shown, none, sizeof none) == 0;
}
