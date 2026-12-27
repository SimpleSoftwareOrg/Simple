#include <stddef.h>

#include "apps/factory/first/first.h"
#include "apps/factory/panels/agents/agents.h"
#include "apps/factory/panels/foryou/foryou.h"
#include "apps/factory/panels/news/news.h"
#include "lib/base/core/buf.h"

enum { LOOK_TITLE = 96 };

typedef struct look_part {
    const char *name;
    const char *type;
    const char *key;
    const char *json;
} look_part;

typedef struct look_panel {
    const char *title;
    const char *words;
    const panel_head *head;
    const char *name;
    panels_draw_fn draw;
    const void *facts;
} look_panel;

static const char look_name[] = "{\"label\":\"Pages of the factory\"}";
static const char look_front[] = "first_tabs";
static const char look_tabs[] = "[{\"title\":\"For you\",\"child\":\"first_page\"},{\"title\":\"Runs\",\"child\":\"run_page\"}]";
static const char look_tabs_behind[] = "[{\"title\":\"For you\",\"child\":\"first_page\"},{\"title\":\"Runs\",\"child\":\"first_behind\"}]";

static const char look_page[] = "[\"first_air\",\"first_waits\",\"foryouC\",\"first_works\",\"agentsC\",\"first_landed\",\"newsC\"]";
static const char look_page_older[] =
    "[\"first_air\",\"first_waits\",\"foryouC\",\"first_older\",\"first_works\",\"agentsC\",\"first_landed\",\"newsC\"]";

static const look_part look_parts[] = {
    {"first_behind", "Column", "children", "[]"},
    {"first_air", "Text", "text", "\"\""},
    {"first_older", "Text", "text", "\"Only 64 runs are remembered. An older patch that still waits is not listed here.\""},
};

static a2ui_view_rc_t look_put(const uiscreens_draw *draw, const look_part *part) {
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(draw->out, core_str_from_cstr(part->name), core_str_from_cstr(part->type));
    if (step_rc != A2UI_VIEW_OK) return step_rc;
    return a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr(part->key), core_str_from_cstr(part->json));
}

static a2ui_view_rc_t look_put_frame(const uiscreens_draw *draw, bool in_front, bool forgotten) {
    const look_part tabs = {look_front, "Tabs", "tabs", in_front ? look_tabs : look_tabs_behind};
    const look_part page = {"first_page", "Column", "children", forgotten ? look_page_older : look_page};
    a2ui_view_rc_t step_rc = look_put(draw, &tabs);
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr("@accessibility"), core_str_from_cstr(look_name));
    if (step_rc == A2UI_VIEW_OK) step_rc = look_put(draw, &page);
    for (size_t index = 0; step_rc == A2UI_VIEW_OK && index < sizeof look_parts / sizeof look_parts[0]; index++) {
        step_rc = look_put(draw, &look_parts[index]);
    }
    return step_rc;
}

static a2ui_view_rc_t look_put_title(const uiscreens_draw *draw, const look_panel *panel) {
    char bytes[LOOK_TITLE];
    core_buf_t line;
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(draw->out, core_str_from_cstr(panel->title), core_str_from_cstr("Text"));
    if (step_rc != A2UI_VIEW_OK) return step_rc;
    (void)core_buf_init(&line, bytes, sizeof bytes);
    core_buf_put_str(&line, core_str_from_cstr("## "));
    core_buf_put_str(&line, core_str_from_cstr(panel->words));
    if (panel->head->heard_s != 0 && panel->head->total != 0) {
        core_buf_put_str(&line, core_str_from_cstr(" ("));
        core_buf_put_u64(&line, panel->head->total);
        core_buf_put_char(&line, ')');
    }
    return a2ui_view_prop_str(draw->out, draw->scratch, core_str_from_cstr("text"), core_buf_str(&line));
}

static a2ui_view_rc_t look_put_panel(const uiscreens_draw *draw, panels_room *room, const look_panel *panel) {
    panels_pen pen = {.surface = draw->out, .scratch = draw->scratch, .room = room, .panel = panel->name};
    uint32_t parts;
    a2ui_view_rc_t step_rc = look_put_title(draw, panel);
    if (step_rc != A2UI_VIEW_OK) return step_rc;
    parts = panel->draw(&pen, panel->facts);
    if (pen.fault != A2UI_VIEW_OK) return pen.fault;
    return parts == 0 ? A2UI_VIEW_BAD_ARG : A2UI_VIEW_OK;
}

static a2ui_view_rc_t look_put_panels(const uiscreens_draw *draw, const first_sight *sight) {
    const first_facts *facts = sight->facts;
    const look_panel panels[] = {
        {"first_waits", "Waiting for your answer", &facts->foryou.head, "foryou", foryou_draw, &facts->foryou},
        {"first_works", "At work now", &facts->agents.head, "agents", agents_draw, &facts->agents},
        {"first_landed", "Published and on main, newest runs first", &facts->news.head, "news", news_draw, &facts->news}};
    a2ui_view_rc_t step_rc = A2UI_VIEW_OK;
    for (size_t index = 0; step_rc == A2UI_VIEW_OK && index < sizeof panels / sizeof panels[0]; index++) {
        step_rc = look_put_panel(draw, sight->room, &panels[index]);
    }
    return step_rc;
}

a2ui_view_rc_t first_render(const uiscreens_draw *draw) {
    const first_sight *sight = draw == NULL ? NULL : draw->state;
    run_screen_sight run;
    uiscreens_draw part;
    a2ui_view_rc_t step_rc;
    if (sight == NULL || draw->bytes != sizeof *sight || draw->surface != 0u) return A2UI_VIEW_BAD_ARG;
    run = *sight->run;
    run.front = look_front;
    part = *draw;
    part.state = &run;
    part.bytes = sizeof run;
    step_rc = run_screen_render(&part);
    if (step_rc == A2UI_VIEW_OK) step_rc = look_put_frame(draw, run_screen_in_front(&run), sight->facts->forgotten > 0);
    return step_rc == A2UI_VIEW_OK ? look_put_panels(draw, sight) : step_rc;
}
