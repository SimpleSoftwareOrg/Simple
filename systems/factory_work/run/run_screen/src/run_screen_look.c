#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"
#include "systems/factory_work/run/run_screen/src/run_screen_data.h"
#include "systems/factory_work/run/run_screen/src/run_screen_page.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

static const char RUN_SCREEN_CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

static core_str_t run_screen_text(const char *text) {
    return core_str_from_cstr(text);
}

static a2ui_view_rc_t run_screen_put_part(const uiscreens_draw *draw, const run_screen_part *part) {
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(draw->out, run_screen_text(part->name), run_screen_text(part->type));
    for (uint32_t index = 0; index < part->count && step_rc == A2UI_VIEW_OK; index++) {
        const run_screen_prop *prop = &part->props[index];
        step_rc = a2ui_view_prop_json(draw->out, draw->scratch, run_screen_text(prop->key), run_screen_text(prop->json));
    }
    if (step_rc != A2UI_VIEW_OK || part->live == RUN_SCREEN_FIXED) return step_rc;
    return run_screen_put_live(draw, draw->state, part->live);
}

a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc;
    if (draw == NULL || draw->out == NULL || draw->scratch == NULL) return A2UI_VIEW_BAD_ARG;
    if (draw->surface != 0u) return A2UI_VIEW_OK;
    if (draw->state != NULL && draw->bytes != sizeof(run_screen_sight)) return A2UI_VIEW_BAD_ARG;
    step_rc = a2ui_view_set_meta(draw->out, run_screen_text("1.0"), run_screen_text("run"), run_screen_text(RUN_SCREEN_CATALOG));
    a2ui_view_send_data_first(draw->out);
    for (uint32_t index = 0; step_rc == A2UI_VIEW_OK && run_screen_part_at(index) != NULL; index++) {
        step_rc = run_screen_put_part(draw, run_screen_part_at(index));
    }
    if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_data(draw, draw->state);
    return step_rc;
}
