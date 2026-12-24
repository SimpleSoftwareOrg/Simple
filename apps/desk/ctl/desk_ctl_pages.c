#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "systems/desk/work/page_run/page_run.h"

_Static_assert(DESKPLAN_FILE_MAX <= DESK_CTL_SETTINGS_FILE_MAX, "a plan fits the file buffer");
_Static_assert(DESKSITE_FILE_MAX <= DESK_CTL_SETTINGS_FILE_MAX, "a description fits the file buffer");

static const char *desk_ctl_pages_reason(desk_pages_where where) {
    static const char *const names[] = {
        [DESK_PAGES_GOOD] = "bad_page_files",    [DESK_PAGES_PLAN_REFUSED] = "bad_page_plan",
        [DESK_PAGES_SITE_REFUSED] = "bad_page_site", [DESK_PAGES_NOT_OF_SITE] = "page_plan_not_of_site",
        [DESK_PAGES_EMPTY_SCREEN] = "page_step_without_control",
        [DESK_PAGES_START_ELSEWHERE] = "page_start_elsewhere", [DESK_PAGES_OPEN_WITHOUT_CLICK] = "page_open_without_click",
        [DESK_PAGES_LEFT_AFTER_TYPING] = "page_left_after_typing", [DESK_PAGES_NO_HASH] = "bad_page_files",
    };
    return names[where];
}

static void desk_ctl_pages_refuse(const desk_pages_error *found, desk_ctl_parse_err *err) {
    char text[DESK_CTL_REASON_MAX] = {0};
    core_buf_t out;
    (void)core_buf_init(&out, text, sizeof text);
    core_buf_put_str(&out, core_str_from_cstr(desk_ctl_pages_reason(found->where)));
    core_buf_put_char(&out, ':');
    core_buf_put_u64(&out, found->reason);
    desk_ctl_set_err(err, found->line, text);
}

static bool desk_ctl_pages_hashes_ok(const desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    const desk_ctl_parsed *cfg = &ctl->stage_settings;
    if (memcmp(ctl->stage_pages.plan_hash, cfg->page_plan_expected_hash, WORK_HASH_BYTES) != 0) {
        desk_ctl_set_err(err, 0u, "page_plan_hash_mismatch");
        return false;
    }
    if (memcmp(ctl->stage_pages.site_hash, cfg->page_site_expected_hash, WORK_HASH_BYTES) != 0) {
        desk_ctl_set_err(err, 0u, "page_site_hash_mismatch");
        return false;
    }
    return true;
}

static bool desk_ctl_pages_read(desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    const desk_ctl_parsed *cfg = &ctl->stage_settings;
    desk_cfg_read_req plan_req = {{cfg->page_plan_file, cfg->page_plan_file_len}, DESKPLAN_FILE_MAX};
    desk_cfg_read_req site_req = {{cfg->page_site_file, cfg->page_site_file_len}, DESKSITE_FILE_MAX};
    desk_pages_error found;
    size_t plan_len = 0u;
    size_t site_len = 0u;
    if (!desk_cfg_read_checked(ctl, &plan_req, &plan_len, err)) return false;
    memcpy(ctl->page_text, ctl->file_buf, plan_len);
    if (!desk_cfg_read_checked(ctl, &site_req, &site_len, err)) return false;
    if (!desk_pages_load(&ctl->stage_pages, (core_str_t){ctl->page_text, plan_len},
                         (core_str_t){(const char *)ctl->file_buf, site_len}, &found)) {
        desk_ctl_pages_refuse(&found, err);
        return false;
    }
    return desk_ctl_pages_hashes_ok(ctl, err);
}

bool desk_ctl_pages_load(desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    ctl->stage_pages.ready = false;
    if (ctl->stage_settings.has_page_plan_ref == 0u) return true;
    if (ctl->has_reader == 0u) {
        desk_ctl_set_err(err, 0u, "page_plan_without_reader");
        return false;
    }
    return desk_ctl_pages_read(ctl, err);
}

static bool desk_ctl_pages_same(const page_run_state *state, const desk_pages_plan *loaded) {
    return state->has_plan != 0u && memcmp(state->plan_hash, loaded->plan_hash, WORK_HASH_BYTES) == 0 &&
           memcmp(state->site_hash, loaded->site_hash, WORK_HASH_BYTES) == 0;
}

bool desk_ctl_pages_apply(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_pages *pages = &app->memory->pages;
    uint16_t selector = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.page_run");
    const page_run_state *state = desk_app_selector_state(app, selector, NULL);
    if (state == NULL || !pages->ready || !pages->loaded.ready || desk_ctl_pages_same(state, &pages->loaded)) return true;
    uint32_t len = desk_pages_event(&pages->loaded, ctl->pack_buf);
    *emitted = true;
    return desk_app_push_input(app, WORK_PAGE_PLAN_LOADED, ctl->pack_buf, len) == DESK_APP_OK;
}
