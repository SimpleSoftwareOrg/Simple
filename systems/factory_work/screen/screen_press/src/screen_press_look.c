#include <stdbool.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum { SCREEN_PRESS_CHILDREN = 2 };

static const char SCREEN_PRESS_CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char SCREEN_PRESS_COUNT_TEXT[] = "{\"@call\":\"formatString\",\"args\":{\"value\":\"Count: ${/count}\"}}";
static const char SCREEN_PRESS_ADD_ACTION[] = "{\"event\":{\"name\":\"add\"}}";

static core_str_t screen_press_text(const char *text) {
    return core_str_from_cstr(text);
}

static a2ui_view_rc_t screen_press_draw_head(const uiscreens_draw *draw) {
    core_str_t children[SCREEN_PRESS_CHILDREN] = {screen_press_text("count_text"), screen_press_text("add_button")};
    a2ui_view_surface_t *out = draw->out;
    a2ui_view_rc_t step_rc = a2ui_view_set_meta(out, screen_press_text("1.0"), screen_press_text("skeleton"),
                                                screen_press_text(SCREEN_PRESS_CATALOG));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, screen_press_text("root"), screen_press_text("Column"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_children(out, draw->scratch, children, SCREEN_PRESS_CHILDREN);
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, screen_press_text("count_text"), screen_press_text("Text"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_json(out, draw->scratch, screen_press_text("text"), screen_press_text(SCREEN_PRESS_COUNT_TEXT));
    }
    return step_rc;
}

static a2ui_view_rc_t screen_press_draw_button(const uiscreens_draw *draw) {
    a2ui_view_surface_t *out = draw->out;
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(out, screen_press_text("add_button"), screen_press_text("Button"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_str(out, draw->scratch, screen_press_text("child"), screen_press_text("add_label"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_json(out, draw->scratch, screen_press_text("action"), screen_press_text(SCREEN_PRESS_ADD_ACTION));
    }
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, screen_press_text("add_label"), screen_press_text("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(out, draw->scratch, screen_press_text("text"), screen_press_text("Add"));
    return step_rc;
}

static bool screen_press_count_of(const uiscreens_draw *draw, screen_count *count) {
    memset(count, 0, sizeof *count);
    if (draw->state == NULL) return true;
    if (draw->bytes != sizeof *count) return false;
    memcpy(count, draw->state, sizeof *count);
    return true;
}

static a2ui_view_rc_t screen_press_render(const uiscreens_draw *draw) {
    screen_count count;
    a2ui_view_rc_t step_rc;
    if (draw == NULL || draw->out == NULL || draw->scratch == NULL) return A2UI_VIEW_BAD_ARG;
    if (draw->surface != 0u) return A2UI_VIEW_OK;
    if (!screen_press_count_of(draw, &count)) return A2UI_VIEW_BAD_ARG;
    step_rc = screen_press_draw_head(draw);
    if (step_rc == A2UI_VIEW_OK) step_rc = screen_press_draw_button(draw);
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_data_i64(draw->out, draw->scratch, screen_press_text("/count"), count.presses);
    }
    return step_rc;
}

const uiscreens_look screen_press_look = {.render = screen_press_render};
