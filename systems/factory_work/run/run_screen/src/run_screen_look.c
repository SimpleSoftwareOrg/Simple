#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

typedef struct run_screen_prop {
    const char *key;
    const char *json;
} run_screen_prop;

typedef struct run_screen_part {
    const char *name;
    const char *type;
    const run_screen_prop *props;
    uint32_t count;
} run_screen_part;

static const char RUN_SCREEN_CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char RUN_SCREEN_ON[] = "true";
static const char RUN_SCREEN_OFF[] = "false";

static const run_screen_prop root_props[] = {
    {"children", "[\"run_title\",\"run_status\",\"run_start\",\"run_stop\",\"run_log\"]"},
};

static const run_screen_prop title_props[] = {{"text", "\"Run\""}};

static const run_screen_prop status_props[] = {
    {"text", "{\"@call\":\"formatString\",\"args\":{\"value\":\"Status: ${/status}\"}}"},
};

static const run_screen_prop start_props[] = {
    {"child", "\"run_start_label\""},
    {"action", "{\"event\":{\"name\":\"start\"}}"},
    {"juiBusy", "{\"@path\":\"/starting\"}"},
    {"@checks", "[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},\"message\":\"Already running\"}]"},
};

static const run_screen_prop start_label_props[] = {{"text", "\"Start\""}};

static const run_screen_prop stop_props[] = {
    {"child", "\"run_stop_label\""},
    {"action", "{\"event\":{\"name\":\"stop\"}}"},
    {"juiBusy", "{\"@path\":\"/stopping\"}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/active\"},\"message\":\"Not running\"}]"},
};

static const run_screen_prop stop_label_props[] = {{"text", "\"Stop\""}};

static const run_screen_prop log_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.log.v1\""},
    {"label", "\"Output\""},
    {"maxLines", "40"},
    {"weight", "1"},
};

static const run_screen_part run_screen_parts[] = {
    {"root", "Column", root_props, sizeof root_props / sizeof root_props[0]},
    {"run_title", "Text", title_props, sizeof title_props / sizeof title_props[0]},
    {"run_status", "Text", status_props, sizeof status_props / sizeof status_props[0]},
    {"run_start", "Button", start_props, sizeof start_props / sizeof start_props[0]},
    {"run_start_label", "Text", start_label_props, sizeof start_label_props / sizeof start_label_props[0]},
    {"run_stop", "Button", stop_props, sizeof stop_props / sizeof stop_props[0]},
    {"run_stop_label", "Text", stop_label_props, sizeof stop_label_props / sizeof stop_label_props[0]},
    {"run_log", "LogView", log_props, sizeof log_props / sizeof log_props[0]},
};

static const char *const run_screen_ends[] = {"unknown", "exit code ", "killed", "timed out", "unknown", "refused"};

static core_str_t run_screen_text(const char *text) {
    return core_str_from_cstr(text);
}

static const char *run_screen_word(const run_view *screen) {
    if (screen == NULL || screen->phase == RUN_SCREEN_IDLE) return "idle";
    if (run_screen_live(screen) && screen->stopping != 0u) return "stopping";
    if (screen->phase == RUN_SCREEN_STARTING) return "starting";
    if (screen->phase == RUN_SCREEN_RUNNING) return "running";
    if (screen->ending > RUN_SCREEN_END_REFUSED) return "unknown";
    return run_screen_ends[screen->ending];
}

static void run_screen_put_code(core_buf_t *buf, int32_t code) {
    int64_t value = code;
    if (value < 0) {
        core_buf_put_char(buf, '-');
        value = -value;
    }
    core_buf_put_u64(buf, (uint64_t)value);
}

size_t run_screen_status(const run_view *screen, char *text, size_t cap) {
    core_buf_t buf;
    if (text == NULL || !core_buf_init(&buf, text, cap)) return 0;
    core_buf_put_char(&buf, '"');
    core_buf_put_str(&buf, run_screen_text(run_screen_word(screen)));
    if (screen != NULL && screen->phase == RUN_SCREEN_ENDED && screen->ending == RUN_SCREEN_END_EXITED) {
        run_screen_put_code(&buf, screen->code);
    }
    core_buf_put_char(&buf, '"');
    return core_buf_overflow(&buf) ? 0u : core_buf_len(&buf);
}

static a2ui_view_rc_t run_screen_put_part(const uiscreens_draw *draw, const run_screen_part *part) {
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(draw->out, run_screen_text(part->name), run_screen_text(part->type));
    for (uint32_t index = 0; index < part->count && step_rc == A2UI_VIEW_OK; index++) {
        const run_screen_prop *prop = &part->props[index];
        step_rc = a2ui_view_prop_json(draw->out, draw->scratch, run_screen_text(prop->key), run_screen_text(prop->json));
    }
    return step_rc;
}

static a2ui_view_rc_t run_screen_flag(const uiscreens_draw *draw, const char *path, bool lit) {
    core_str_t json = run_screen_text(lit ? RUN_SCREEN_ON : RUN_SCREEN_OFF);
    return a2ui_view_set_data_json(draw->out, draw->scratch, run_screen_text(path), json);
}

static a2ui_view_rc_t run_screen_data(const uiscreens_draw *draw, const run_view *screen) {
    char status[RUN_SCREEN_STATUS_MAX];
    core_str_t said = {status, run_screen_status(screen, status, sizeof status)};
    a2ui_view_rc_t step_rc = run_screen_flag(draw, "/active", run_screen_live(screen));
    if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_flag(draw, "/starting", screen != NULL && screen->phase == RUN_SCREEN_STARTING);
    if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_flag(draw, "/stopping", screen != NULL && screen->stopping != 0u);
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_set_data_json(draw->out, draw->scratch, run_screen_text("/status"), said);
    return step_rc;
}

static a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc;
    if (draw == NULL || draw->out == NULL || draw->scratch == NULL) return A2UI_VIEW_BAD_ARG;
    if (draw->surface != 0u) return A2UI_VIEW_OK;
    if (draw->state != NULL && draw->bytes != sizeof(run_view)) return A2UI_VIEW_BAD_ARG;
    step_rc = a2ui_view_set_meta(draw->out, run_screen_text("1.0"), run_screen_text("run"), run_screen_text(RUN_SCREEN_CATALOG));
    for (size_t index = 0; index < sizeof run_screen_parts / sizeof run_screen_parts[0]; index++) {
        if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_put_part(draw, &run_screen_parts[index]);
    }
    if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_data(draw, draw->state);
    return step_rc;
}

const uiscreens_look run_screen_look = {.render = run_screen_render};
