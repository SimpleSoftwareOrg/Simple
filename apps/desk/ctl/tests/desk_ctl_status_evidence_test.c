#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/desk/system/desk_system.h"

enum {
    STATUS_EVIDENCE_SITE = 1,
    STATUS_EVIDENCE_RUN = 5,
    STATUS_EVIDENCE_OTHER_RUN = 6,
    STATUS_EVIDENCE_NOW_S = 1800000000,
    STATUS_EVIDENCE_TEXT_BYTES = 8192
};

static desk_ctl_state status_evidence_ctl;
static desk_app status_evidence_app;
static desk_system_binding status_evidence_binding;
static const ev_system *status_evidence_systems[1];
static ev_application status_evidence_application;
static evwire_report status_evidence_report;
static evplan_kind status_evidence_kinds[DESK_APP_PLAN_KINDS];
static evplan_ref status_evidence_refs[DESK_APP_PLAN_REFS];
static evplan_instance status_evidence_instances[DESK_APP_PLAN_INSTANCES];
static char status_evidence_text[STATUS_EVIDENCE_TEXT_BYTES + 1];

static bool status_evidence_build_plan(void) {
    evplan_args args = {
        .application = &status_evidence_application,
        .mode = EVWIRE_STRICT,
        .tables = {.kinds = status_evidence_kinds, .kind_cap = DESK_APP_PLAN_KINDS,
                   .refs = status_evidence_refs, .ref_cap = DESK_APP_PLAN_REFS,
                   .instances = status_evidence_instances, .instance_cap = DESK_APP_PLAN_INSTANCES},
    };
    if (!desk_system_bind(&status_evidence_binding, DESK_APP_SYSTEM + 1u)) return false;
    status_evidence_systems[0] = &status_evidence_binding.system;
    status_evidence_application = (ev_application){.name = "desk", .systems = status_evidence_systems, .system_count = 1u};
    return evplan_build(&status_evidence_app.host.plan, &args, &status_evidence_report) == EVPLAN_OK;
}

static void *status_evidence_state_of(const ev_module *module) {
    uint16_t count = evplan_instance_count(&status_evidence_app.host.plan, DESK_APP_SYSTEM);
    for (uint16_t index = 0u; index < count; index++) {
        evplan_instance *instance = evplan_instance_at(&status_evidence_app.host.plan, DESK_APP_SYSTEM, index);
        if (instance != NULL && instance->module == module) return instance->state;
    }
    return NULL;
}

static bool status_evidence_stopped_site(void) {
    site_rest_state *rest;
    desk_ctl_site_map *site = &status_evidence_ctl.active_settings.sites[0];
    memset(&status_evidence_ctl, 0, sizeof status_evidence_ctl);
    memset(&status_evidence_app, 0, sizeof status_evidence_app);
    if (!status_evidence_build_plan()) return false;
    status_evidence_app.open = 1u;
    status_evidence_app.host.open = true;
    status_evidence_app.sel_evidence = evhost_selector(&status_evidence_app.host, DESK_APP_SYSTEM, "work.evidence");
    status_evidence_app.sel_site_rest = evhost_selector(&status_evidence_app.host, DESK_APP_SYSTEM, "work.site_rest");
    rest = status_evidence_state_of(&site_rest_module);
    if (rest == NULL) return false;
    memset(rest, 0, sizeof *rest);
    rest->items[0] = (site_rest_item){.run_id = STATUS_EVIDENCE_RUN, .stop_reason = WORK_STOP_UNEXPECTED_SCREEN, .used = 1u};
    site_rest_site_key(STATUS_EVIDENCE_SITE, rest->items[0].site_key);
    status_evidence_ctl.active_settings.site_count = 1u;
    *site = (desk_ctl_site_map){.site_id = STATUS_EVIDENCE_SITE, .name_len = 10u, .used = 1u};
    memcpy(site->name, "site_alpha", 10u);
    return true;
}

static void status_evidence_put_frames(evidence_state *evidence, uint32_t count) {
    memset(evidence, 0, sizeof *evidence);
    for (uint32_t index = 0u; index < count; index++) {
        evidence->frames[index] = (evidence_frame){.order_seq = index + 1u, .run_id = STATUS_EVIDENCE_RUN, .used = 1u};
        memset(evidence->frames[index].frame_hash, (int)(index + 1u), WORK_HASH_BYTES);
    }
}

static bool status_evidence_names(uint8_t hash_byte) {
    char line[128];
    core_buf_t want;
    core_buf_t out;
    uint8_t hash[WORK_HASH_BYTES];
    char hex[DESK_CTL_HASH_SIGNS + 1u];
    memset(hash, hash_byte, sizeof hash);
    desk_ctl_hex_lower(hash, sizeof hash, hex);
    hex[DESK_CTL_HASH_SIGNS] = '\0';
    CORE_BUF_START(&want, line);
    core_buf_put_str(&want, core_str_from_cstr("site.site_alpha.evidence_hash="));
    core_buf_put_str(&want, core_str_from_cstr(hex));
    core_buf_put_str(&want, core_str_from_cstr("\n"));
    if (core_buf_overflow(&want) || core_buf_len(&want) >= sizeof line) return false;
    line[core_buf_len(&want)] = '\0';
    if (!core_buf_init(&out, status_evidence_text, STATUS_EVIDENCE_TEXT_BYTES)) return false;
    if (!desk_ctl_render_status(&status_evidence_app, &status_evidence_ctl, STATUS_EVIDENCE_NOW_S, &out)) return false;
    status_evidence_text[core_buf_len(&out)] = '\0';
    return strstr(status_evidence_text, line) != NULL;
}

static void t_status_evidence_short_run_names_newest_frame(ctest_t *test) {
    evidence_state *evidence;
    CHECK(test, status_evidence_stopped_site());
    evidence = status_evidence_state_of(&evidence_module);
    CHECK(test, evidence != NULL);
    if (evidence == NULL) return;
    status_evidence_put_frames(evidence, 3u);
    CHECK(test, status_evidence_names(3u));
}

static void t_status_evidence_long_run_names_newest_frame(ctest_t *test) {
    evidence_state *evidence;
    CHECK(test, status_evidence_stopped_site());
    evidence = status_evidence_state_of(&evidence_module);
    CHECK(test, evidence != NULL);
    if (evidence == NULL) return;
    status_evidence_put_frames(evidence, 70u);
    CHECK(test, status_evidence_names(70u));
}

static void t_status_evidence_frame_of_other_run_is_not_named(ctest_t *test) {
    evidence_state *evidence;
    CHECK(test, status_evidence_stopped_site());
    evidence = status_evidence_state_of(&evidence_module);
    CHECK(test, evidence != NULL);
    if (evidence == NULL) return;
    status_evidence_put_frames(evidence, 70u);
    evidence->frames[69].run_id = STATUS_EVIDENCE_OTHER_RUN;
    CHECK(test, status_evidence_names(69u));
}

CTEST_SUITE("desk_ctl_status_evidence",
            {"short_run_names_newest_frame", t_status_evidence_short_run_names_newest_frame},
            {"long_run_names_newest_frame", t_status_evidence_long_run_names_newest_frame},
            {"frame_of_other_run_is_not_named", t_status_evidence_frame_of_other_run_is_not_named})
