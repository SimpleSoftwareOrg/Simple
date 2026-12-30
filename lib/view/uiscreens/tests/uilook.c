#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "lib/view/uiscreens/tests/uilook.h"

static const char CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char COUNT_TEXT[] = "{\"@call\":\"formatString\",\"args\":{\"value\":\"Count: ${/count}\"}}";
static const char ADD_ACTION[] = "{\"event\":{\"name\":\"add\"}}";
static const char LONG_ID[] = "abcdefghijklmnopqrstuvwxyz0123456";
static const char LETTERS[] = "abcdefghijklmnopqrstuvwxyz";

static const char CREATE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"skeleton\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n";
static const char COMPONENTS[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"skeleton\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"count_text\",\"add_button\"]},"
    "{\"id\":\"count_text\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"Count: ${/count}\"}}},"
    "{\"id\":\"add_button\",\"component\":\"Button\",\"child\":\"add_label\","
    "\"action\":{\"event\":{\"name\":\"add\"}}},"
    "{\"id\":\"add_label\",\"component\":\"Text\",\"text\":\"Add\"}]}}\n";
static const char FULL_DATA[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"value\":{\"count\":";
static const char FULL_END[] = "}}}\n";
static const char DIFF_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"path\":\"/count\",\"value\":";
static const char DIFF_END[] = "}}\n";
static const char DELETE_HEAD[] = "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"";
static const char DELETE_END[] = "\"}}\n";

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static a2ui_view_rc_t draw_head(const uiscreens_draw *draw) {
    core_str_t children[UILOOK_CHILDREN] = {text_of("count_text"), text_of("add_button")};
    a2ui_view_surface_t *out = draw->out;
    a2ui_view_rc_t step_rc = a2ui_view_set_meta(out, text_of("1.0"), text_of("skeleton"), text_of(CATALOG));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, text_of("root"), text_of("Column"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_children(out, draw->scratch, children, UILOOK_CHILDREN);
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, text_of("count_text"), text_of("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_json(out, draw->scratch, text_of("text"), text_of(COUNT_TEXT));
    return step_rc;
}

static a2ui_view_rc_t draw_button(const uiscreens_draw *draw) {
    a2ui_view_surface_t *out = draw->out;
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(out, text_of("add_button"), text_of("Button"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(out, draw->scratch, text_of("child"), text_of("add_label"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_json(out, draw->scratch, text_of("action"), text_of(ADD_ACTION));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, text_of("add_label"), text_of("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(out, draw->scratch, text_of("text"), text_of("Add"));
    return step_rc;
}

static a2ui_view_rc_t draw_data(const uilook_state *state, const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc = a2ui_view_set_data_i64(draw->out, draw->scratch, text_of("/count"), state->count);
    if (state->pad.len == 0u) return step_rc;
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_set_data_json(draw->out, draw->scratch, text_of("/pad"), state->pad);
    if (step_rc == A2UI_VIEW_OK && state->twice != 0u) {
        step_rc = a2ui_view_set_data_json(draw->out, draw->scratch, text_of("/more"), state->pad);
    }
    return step_rc;
}

static a2ui_view_rc_t draw_second(const uilook_state *state, const uiscreens_draw *draw) {
    const char *name = state->long_id != 0u ? LONG_ID : "second";
    a2ui_view_rc_t step_rc;
    if (state->second == 0u) return A2UI_VIEW_OK;
    step_rc = a2ui_view_set_meta(draw->out, text_of("1.0"), text_of(name), text_of(CATALOG));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(draw->out, text_of("root"), text_of("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(draw->out, draw->scratch, text_of("text"), text_of("Hi"));
    return step_rc;
}

a2ui_view_rc_t uilook_draw(const uilook_state *state, const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc;
    if (state == NULL || draw == NULL || draw->out == NULL || state->broken != 0u) return A2UI_VIEW_BAD_ARG;
    if (draw->surface != 0u) return draw_second(state, draw);
    step_rc = draw_head(draw);
    if (step_rc == A2UI_VIEW_OK) step_rc = draw_button(draw);
    if (step_rc == A2UI_VIEW_OK) step_rc = draw_data(state, draw);
    return step_rc;
}

static a2ui_view_rc_t look_render(const uiscreens_draw *draw) {
    uilook_state state;
    if (draw == NULL || draw->state == NULL || draw->bytes < sizeof state) return A2UI_VIEW_BAD_ARG;
    memcpy(&state, draw->state, sizeof state);
    return uilook_draw(&state, draw);
}

const uiscreens_look uilook_look = {.render = look_render};

static void init_arena(a2ui_view_surface_t *surface, uilook_arena *arena) {
    a2ui_view_caps_t caps = {UILOOK_COMPS, UILOOK_PROPS, UILOOK_DATA, UILOOK_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    testfit_sure(a2ui_view_init(surface, &caps, &mem) == A2UI_VIEW_OK);
}

bool uilook_init(uilook_room *room, uiscreens *screens, const uiscreens_look *look, uint32_t surfaces) {
    uiscreens_config config;
    if (room == NULL || surfaces > UILOOK_SURFACES) return false;
    for (uint32_t index = 0; index < UILOOK_SURFACES; index++) {
        init_arena(&room->held[index], &room->arenas[index]);
        init_arena(&room->next[index], &room->arenas[UILOOK_SURFACES + index]);
    }
    config = (uiscreens_config){.look = look, .held = room->held, .next = room->next, .scratch = &room->scratch,
                                .surface_count = surfaces};
    return uiscreens_init(screens, &config);
}

core_str_t uilook_pad(char *room, uint32_t pad, int64_t count) {
    int64_t letter = count % UILOOK_LETTERS;
    if (room == NULL || pad == 0u || pad > UILOOK_PAD_MAX) return (core_str_t){NULL, 0u};
    if (letter < 0) letter += UILOOK_LETTERS;
    room[0] = '"';
    memset(room + 1, LETTERS[letter], pad);
    room[pad + 1u] = '"';
    return (core_str_t){room, pad + 2u};
}

void uilook_full(core_buf_t *out, uint64_t count) {
    core_buf_put_str(out, text_of(CREATE));
    core_buf_put_str(out, text_of(COMPONENTS));
    core_buf_put_str(out, text_of(FULL_DATA));
    core_buf_put_u64(out, count);
    core_buf_put_str(out, text_of(FULL_END));
}

void uilook_diff(core_buf_t *out, uint64_t count) {
    core_buf_put_str(out, text_of(DIFF_DATA));
    core_buf_put_u64(out, count);
    core_buf_put_str(out, text_of(DIFF_END));
}

void uilook_delete(core_buf_t *out, const char *surface) {
    core_buf_put_str(out, text_of(DELETE_HEAD));
    core_buf_put_str(out, text_of(surface));
    core_buf_put_str(out, text_of(DELETE_END));
}
