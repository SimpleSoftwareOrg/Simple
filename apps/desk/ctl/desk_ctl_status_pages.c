#include "apps/desk/ctl/desk_ctl.h"
#include "lib/rt/evhost/evhost.h"
#include "systems/desk/work/page_run/page_run.h"
#include "systems/desk/work/run_yes/run_yes.h"

static const int64_t desk_stp_second = 1000000;

static const void *desk_stp_state(const desk_app *app, const char *name, uint32_t bytes) {
    uint32_t found = 0u;
    const void *state = desk_app_selector_state(app, evhost_selector(&app->host, DESK_APP_SYSTEM, name), &found);
    return found == bytes ? state : NULL;
}

static void desk_stp_put_ending(const page_run_state *state, core_buf_t *out) {
    if (state == NULL || state->ending == 0u) return;
    desk_ctl_status_put_kv(out, "page_run_ending", state->release_tries < PAGE_RUN_RELEASE_TRIES
                                                       ? "waits until the keys and the button are released, no run starts before"
                                                       : "keys and button not known to be released, no run starts; look at the guest, "
                                                         "then restart the worker");
}

static const char *desk_stp_yes_name(const run_yes_state *yes) {
    if (yes->taken_back != 0u) return "taken_back";
    if (yes->used == 0u) return "not_used_yet";
    return yes->run_open != 0u && yes->used_run_id == yes->run_id ? "in_use" : "used";
}

static void desk_stp_put_yes(const run_yes_state *yes, core_buf_t *out) {
    if (yes == NULL || yes->person_id == 0u) return;
    desk_ctl_status_put_kv(out, "run_yes", desk_stp_yes_name(yes));
    desk_ctl_status_put_kv(out, "run_yes_way", "command_on_the_host");
    desk_ctl_status_put_u64(out, "run_yes_person", yes->person_id);
    desk_st_put_i64(out, "run_yes_given_utc", yes->given_time_us / desk_stp_second);
    desk_st_put_i64(out, "run_yes_ends_utc", yes->end_time_us / desk_stp_second);
    if (yes->used != 0u) desk_ctl_status_put_u64(out, "run_yes_run", yes->used_run_id);
}

void desk_ctl_status_put_pages(const desk_app *app, core_buf_t *out) {
    if (app == NULL || out == NULL) return;
    desk_stp_put_ending(desk_stp_state(app, "work.page_run", sizeof(page_run_state)), out);
    desk_stp_put_yes(desk_stp_state(app, "work.run_yes", sizeof(run_yes_state)), out);
}
