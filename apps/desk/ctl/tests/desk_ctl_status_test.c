#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/desk/system/desk_system.h"
#include "systems/desk/work/page_run/page_run.h"
#include "systems/desk/work/run_yes/run_yes.h"
#include "systems/desk/work/verify_client/verify_client.h"

enum {
    DESK_CTL_STATUS_TEST_BUF_BYTES = 8192
};

typedef struct desk_ctl_status_test_host {
    desk_system_binding binding;
    const ev_system *systems[1];
    ev_application application;
    evplan plan;
    evwire_report report;
    evplan_kind kinds[DESK_APP_PLAN_KINDS];
    evplan_ref refs[DESK_APP_PLAN_REFS];
    evplan_instance instances[DESK_APP_PLAN_INSTANCES];
} desk_ctl_status_test_host;

static const char *const desk_ctl_status_test_old_lines[] = {
    "updated_utc=1800000000\n",
    "console_locked=true\n",
    "console_lock_reason=start\n",
    "console_lock_since_utc=0\n",
    "monitor=down\n",
    "input_events_since_lock=0\n",
    "capture_events_since_lock=0\n",
    "job=none\n",
    "job_step=0\n",
    "job_phase=idle\n",
    "last_claim_utc=0\n",
    "last_claim_outcome=none\n",
    "last_report_utc=0\n",
    "last_report_outcome=none\n",
    "settings_errors=0\n",
    "settings_error_line=0\n",
    "settings_error_reason=none\n",
    "spool_ignored=0\n",
    "last_clear_site=none\n",
    "last_clear_outcome=none\n",
    "last_clear_reason=none\n",
    "last_control_site=none\n",
    "last_control_command=none\n",
    "last_control_outcome=none\n",
    "last_control_reason=none\n",
    "site.site_alpha.enabled=true\n",
    "site.site_alpha.in_hours=true\n",
    "site.site_alpha.resting_until_utc=0\n",
    "site.site_alpha.rest_length_s=0\n",
    "site.site_alpha.warnings_7d=0\n",
    "site.site_alpha.stopped=false\n",
    "site.site_alpha.stop_reason=none\n",
    "site.site_alpha.stop_since_utc=0\n",
    "site.site_alpha.evidence_hash=none\n",
};

static desk_ctl_state desk_ctl_status_test_ctl;
static evidence_state desk_ctl_status_test_evi;
static desk_ctl_status_obs desk_ctl_status_test_obs;
static desk_app desk_ctl_status_test_app;
static char desk_ctl_status_test_small[256];
static char desk_ctl_status_test_status[DESK_CTL_STATUS_TEST_BUF_BYTES];
static char desk_ctl_status_test_medium[4096];
static char desk_ctl_status_test_file[DESK_CTL_STATUS_TEST_BUF_BYTES];
static simfs_t desk_ctl_status_test_fs;
static _Alignas(16) unsigned char desk_ctl_status_test_fs_mem[32768];
static simclock_t desk_ctl_status_test_clock;
static desk_ctl_status_test_host desk_ctl_status_test_host_state;

static bool desk_ctl_status_test_has(const char *text, size_t text_len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || text_len < needle_len) return false;
    for (size_t pos = 0u; pos + needle_len <= text_len; pos++) {
        if (memcmp(text + pos, needle, needle_len) == 0) return true;
    }
    return false;
}

static void *desk_ctl_status_test_module_state(desk_app *app, const ev_module *module) {
    uint16_t count = evplan_instance_count(&app->host.plan, DESK_APP_SYSTEM);
    for (uint16_t index = 0u; index < count; index++) {
        evplan_instance *instance = evplan_instance_at(&app->host.plan, DESK_APP_SYSTEM, index);
        if (instance != NULL && instance->module == module) {
            return instance->state;
        }
    }
    return NULL;
}

static verify_client_state *desk_ctl_status_test_client(desk_app *app) {
    verify_client_state *state = desk_ctl_status_test_module_state(app, &verify_client_module);
    return state;
}

static bool desk_ctl_status_test_open_plan(desk_ctl_status_test_host *setup) {
    evplan_args args = {
        .application = &setup->application,
        .mode = EVWIRE_STRICT,
        .tables = {.kinds = setup->kinds, .kind_cap = DESK_APP_PLAN_KINDS,
                   .refs = setup->refs, .ref_cap = DESK_APP_PLAN_REFS,
                   .instances = setup->instances, .instance_cap = DESK_APP_PLAN_INSTANCES},
    };
    return evplan_build(&setup->plan, &args, &setup->report) == EVPLAN_OK;
}

static void desk_ctl_status_test_lookup(desk_app *app) {
    app->sel_input = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.input");
    app->sel_screen = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.screen");
    app->sel_gate = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.guest_gate");
    app->sel_console = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.console_lock");
    app->sel_run = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.run");
    app->sel_verify = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.verify");
    app->sel_evidence = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.evidence");
    app->sel_site_rest = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.site_rest");
    app->sel_club_calls = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.club_calls");
    app->sel_content_bind = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.content_bind");
}

static bool desk_ctl_status_test_attach(desk_app *app) {
    desk_ctl_status_test_host *setup = &desk_ctl_status_test_host_state;
    memset(app, 0, sizeof *app);
    memset(setup, 0, sizeof *setup);
    if (!desk_system_bind(&setup->binding, DESK_APP_SYSTEM + 1u)) return false;
    setup->systems[0] = &setup->binding.system;
    setup->application = (ev_application){.name = "desk", .systems = setup->systems, .system_count = 1u};
    if (!desk_ctl_status_test_open_plan(setup)) return false;
    app->open = 1u;
    app->host.open = true;
    app->host.plan = setup->plan;
    desk_ctl_status_test_lookup(app);
    return desk_ctl_status_test_client(app) != NULL;
}

static void desk_ctl_status_test_set_local(verify_client_state *client,
                                           const uint32_t counts[4]) {
    client->run.run_id = 9u;
    client->run.local_asked = counts[0];
    client->run.local_matched = counts[1];
    client->run.local_model = counts[2];
    client->run.local_no = counts[3];
    client->run.valid = 1u;
}

static const uint32_t desk_ctl_status_test_counts_run[4] = {3u, 2u, 1u, 0u};
static const uint32_t desk_ctl_status_test_counts_max[4] = {
    UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX
};

static void desk_ctl_status_test_fill_max_texts(desk_ctl_state *ctl) {
    memset(ctl->settings_error_reason, 'r', sizeof ctl->settings_error_reason - 1u);
    memset(ctl->last_clear_site, 'c', sizeof ctl->last_clear_site - 1u);
    memset(ctl->last_clear_outcome, 'o', sizeof ctl->last_clear_outcome - 1u);
    memset(ctl->last_clear_reason, 'r', sizeof ctl->last_clear_reason - 1u);
    memset(ctl->last_control_site, 's', sizeof ctl->last_control_site - 1u);
    memset(ctl->last_control_command, 'm', sizeof ctl->last_control_command - 1u);
    memset(ctl->last_control_outcome, 'o', sizeof ctl->last_control_outcome - 1u);
    memset(ctl->last_control_reason, 'r', sizeof ctl->last_control_reason - 1u);
}

static int64_t desk_ctl_status_test_max_now_s(void) {
    return INT64_MAX / INT64_C(1000000);
}

static void desk_ctl_status_test_fill_max_refusals(desk_ctl_state *ctl) {
    int64_t base_us = (desk_ctl_status_test_max_now_s() - INT64_C(3600)) * INT64_C(1000000);
    ctl->obs.refusal_head = 0u;
    ctl->obs.refusal_count = 0u;
    for (uint32_t index = 0u; index < DESK_CTL_REFUSAL_RING_CAP; index++) {
        desk_ctl_status_note_refusal(&ctl->obs, base_us + (int64_t)index);
    }
}

static void desk_ctl_status_test_fill_max_evidence(evidence_state *evi) {
    memset(evi, 0, sizeof *evi);
    evi->runs[0] = (evidence_run){.run_id = 5u, .last_seq = 1u, .order_rank = 1u,
                                  .tokens_in = UINT64_MAX, .tokens_out = UINT64_MAX, .used = 1u};
}

static void desk_ctl_status_test_fill_site(desk_ctl_site_map *map, uint16_t site_id,
                                           const char *name, size_t name_len) {
    map->site_id = site_id;
    map->name_len = (uint8_t)name_len;
    map->used = 1u;
    memcpy(map->name, name, name_len);
}

static void desk_ctl_status_test_fill_max_sites(desk_ctl_state *ctl) {
    char name[32];
    memset(name, 'a', sizeof name);
    memcpy(name, "site_", 5u);
    ctl->active_settings.site_count = 32u;
    for (uint32_t index = 0u; index < 32u; index++) {
        desk_ctl_status_test_fill_site(&ctl->active_settings.sites[index],
                                       (uint16_t)(index + 1u), name, 32u);
    }
}

static void desk_ctl_status_test_fill_max_ctl(desk_ctl_state *ctl) {
    memset(ctl, 0, sizeof *ctl);
    desk_ctl_status_test_fill_max_sites(ctl);
    ctl->obs.input_since_lock = UINT64_MAX;
    ctl->obs.capture_since_lock = UINT64_MAX;
    ctl->obs.last_claim_utc = INT64_MAX;
    ctl->obs.last_claim_outcome = 5u;
    ctl->obs.last_report_utc = INT64_MAX;
    ctl->obs.last_report_outcome = 4u;
    ctl->obs.last_club_stop_utc = INT64_MAX;
    ctl->obs.last_club_stop = 8u;
    ctl->settings_errors = UINT64_MAX;
    ctl->settings_error_line = UINT32_MAX;
    ctl->spool_ignored = UINT64_MAX;
}

static bool desk_ctl_status_test_fill_max_pages(desk_app *app) {
    page_run_state *pages = desk_ctl_status_test_module_state(app, &page_run_module);
    run_yes_state *yes = desk_ctl_status_test_module_state(app, &run_yes_module);
    if (pages == NULL || yes == NULL) return false;
    pages->ending = 1u;
    pages->release_tries = PAGE_RUN_RELEASE_TRIES;
    *yes = (run_yes_state){.given_time_us = INT64_MAX, .end_time_us = INT64_MAX, .person_id = UINT32_MAX, .used_run_id = UINT32_MAX, .used = 1u};
    return true;
}

static bool desk_ctl_status_test_prepare_bound(verify_client_state **out_client) {
    evidence_state *evi;
    desk_ctl_status_test_fill_max_ctl(&desk_ctl_status_test_ctl);
    desk_ctl_status_test_fill_max_texts(&desk_ctl_status_test_ctl);
    desk_ctl_status_test_fill_max_refusals(&desk_ctl_status_test_ctl);
    if (!desk_ctl_status_test_attach(&desk_ctl_status_test_app)) return false;
    *out_client = desk_ctl_status_test_client(&desk_ctl_status_test_app);
    if (*out_client == NULL) return false;
    evi = desk_ctl_status_test_module_state(&desk_ctl_status_test_app, &evidence_module);
    if (evi == NULL) return false;
    desk_ctl_status_test_set_local(*out_client, desk_ctl_status_test_counts_max);
    desk_ctl_status_test_fill_max_evidence(evi);
    return desk_ctl_status_test_fill_max_pages(&desk_ctl_status_test_app);
}

static void desk_ctl_status_test_note_run(desk_ctl_state *ctl, int64_t time_us, uint8_t stop_reason) {
    work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_STOPPED,
                            .stop_reason = stop_reason, .next_action = WORK_NEXT_PERSON};
    unsigned char payload[sizeof ended];
    evhost_delivery delivery = {0};
    memcpy(payload, &ended, sizeof ended);
    delivery.system = DESK_APP_SYSTEM;
    delivery.head.kind = WORK_RUN_ENDED;
    delivery.head.len = desk_ctl_u32_from_size(sizeof ended);
    delivery.head.time_us = time_us;
    delivery.payload = payload;
    desk_ctl_observe(ctl, &delivery);
}

static bool desk_ctl_status_test_old_order(core_buf_t *out, const char *const *lines,
                                           uint32_t count) {
    core_str_t text = core_buf_str(out);
    size_t cursor = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        size_t needle_len = strlen(lines[index]);
        bool found = false;
        for (size_t pos = cursor; pos + needle_len <= text.len; pos++) {
            if (memcmp(text.ptr + pos, lines[index], needle_len) != 0) continue;
            cursor = pos + needle_len;
            found = true;
            break;
        }
        if (!found) return false;
    }
    return true;
}

static void t_desk_ctl_status_facts_known_tokens(ctest_t *test) {
    core_buf_t out;
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    memset(&desk_ctl_status_test_evi, 0, sizeof desk_ctl_status_test_evi);
    desk_ctl_status_test_evi.runs[0] = (evidence_run){.run_id = 7u, .last_seq = 100u, .order_rank = 5u,
                                                      .tokens_in = 1234u, .tokens_out = 56u, .used = 1u};
    desk_ctl_status_test_evi.runs[1] = (evidence_run){.run_id = 8u, .last_seq = 150u, .order_rank = 6u,
                                                      .tokens_in = 99u, .tokens_out = 99u,
                                                      .active = 1u, .used = 1u};
    desk_ctl_status_test_evi.runs[2] = (evidence_run){.run_id = 6u, .last_seq = 90u, .order_rank = 4u,
                                                      .tokens_in = 77u, .tokens_out = 88u, .used = 1u};
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_small, sizeof desk_ctl_status_test_small));
    desk_ctl_status_put_facts(&desk_ctl_status_test_evi, &desk_ctl_status_test_ctl, 1800000000, &out);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "last_run_tokens_in=1234\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "last_run_tokens_out=56\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "verifier_refusals_7d=0\n"));
}

static void t_desk_ctl_status_facts_unknown_and_zero_tokens(ctest_t *test) {
    core_buf_t out;
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    memset(&desk_ctl_status_test_evi, 0, sizeof desk_ctl_status_test_evi);
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_small, sizeof desk_ctl_status_test_small));
    desk_ctl_status_put_facts(&desk_ctl_status_test_evi, &desk_ctl_status_test_ctl, 1800000000, &out);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "last_run_tokens_in=none\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "last_run_tokens_out=none\n"));
    memset(&desk_ctl_status_test_evi, 0, sizeof desk_ctl_status_test_evi);
    desk_ctl_status_test_evi.runs[0] = (evidence_run){.run_id = 3u, .last_seq = 10u, .order_rank = 1u, .used = 1u};
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_small, sizeof desk_ctl_status_test_small));
    desk_ctl_status_put_facts(&desk_ctl_status_test_evi, &desk_ctl_status_test_ctl, 1800000000, &out);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "last_run_tokens_in=0\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_small, core_buf_len(&out), "last_run_tokens_out=0\n"));
}

static void t_desk_ctl_status_refusals_seven_days(ctest_t *test) {
    uint64_t count = 0u;
    int64_t base_us = INT64_C(1800000000) * INT64_C(1000000);
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    desk_ctl_status_test_note_run(&desk_ctl_status_test_ctl, base_us, WORK_STOP_VERIFIER_REFUSED);
    desk_ctl_status_test_note_run(&desk_ctl_status_test_ctl, base_us, WORK_STOP_UNEXPECTED_SCREEN);
    CHECK(test, desk_ctl_status_refusals_7d(&desk_ctl_status_test_ctl.obs, 1800000000, &count));
    CHECK_EQ_U64(test, count, 1u);
    CHECK(test, desk_ctl_status_refusals_7d(&desk_ctl_status_test_ctl.obs, 1800000000 + 604800, &count));
    CHECK_EQ_U64(test, count, 1u);
    CHECK(test, desk_ctl_status_refusals_7d(&desk_ctl_status_test_ctl.obs, 1800000000 + 604801, &count));
    CHECK_EQ_U64(test, count, 0u);
}

static void t_desk_ctl_status_refusals_ring_capacity(ctest_t *test) {
    uint64_t count = 0u;
    int64_t base_us = INT64_C(1800000000) * INT64_C(1000000);
    memset(&desk_ctl_status_test_obs, 0, sizeof desk_ctl_status_test_obs);
    for (uint32_t index = 0u; index < 257u; index++) {
        desk_ctl_status_note_refusal(&desk_ctl_status_test_obs, base_us + index);
    }
    CHECK(test, desk_ctl_status_refusals_7d(&desk_ctl_status_test_obs, 1800000000, &count));
    CHECK(test, desk_ctl_status_refusals_7d(&desk_ctl_status_test_obs, 1800000000 + 1, &count));
    CHECK_EQ_U64(test, count, 256u);
}

static void desk_ctl_status_test_write_at_cap(ctest_t *test, desk_ctl_state *ctl, desk_app *app) {
    ports_kfs_t port;
    size_t got = 0u;
    CHECK(test, simfs_init(&desk_ctl_status_test_fs, desk_ctl_status_test_fs_mem,
                           sizeof desk_ctl_status_test_fs_mem, 4u, 16384u));
    simclock_init(&desk_ctl_status_test_clock, 5000u);
    simclock_wall_set(&desk_ctl_status_test_clock, 1800000000, 0u);
    ctl->has_status = 1u;
    ctl->status_files = simfs_port(&desk_ctl_status_test_fs);
    ctl->mono = simclock_port(&desk_ctl_status_test_clock);
    ctl->wall = simclock_wall_port(&desk_ctl_status_test_clock);
    memcpy(ctl->status_file_name, "desk.status", 11u);
    CHECK(test, desk_ctl_maybe_write_status(app, ctl, true));
    port = simfs_port(&desk_ctl_status_test_fs);
    CHECK(test, port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"),
                                   desk_ctl_status_test_file, sizeof desk_ctl_status_test_file,
                                   &got) == PORTS_KFS_OK);
    CHECK(test, got <= 8192u);
    CHECK(test, got >= 4096u);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got, "sites_truncated=true\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got, "last_run_tokens_in=none\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got, "verifier_refusals_7d=0\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got,
                                         "site.site_aaaaaaaaaaaaaaaaaaaaaaaaaaa.enabled=true\n"));
}

static void t_desk_ctl_status_cap_at_max_sites(ctest_t *test) {
    core_buf_t out;
    bool rendered;
    size_t length;
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    memset(&desk_ctl_status_test_app, 0, sizeof desk_ctl_status_test_app);
    desk_ctl_status_test_fill_max_sites(&desk_ctl_status_test_ctl);
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_status, sizeof desk_ctl_status_test_status));
    rendered = desk_ctl_render_status(&desk_ctl_status_test_app, &desk_ctl_status_test_ctl, 1800000000, &out);
    length = core_buf_len(&out);
    CHECK(test, rendered);
    CHECK(test, length <= 8192u);
    CHECK(test, length >= 4096u);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_status, length, "sites_truncated=true\n"));
    desk_ctl_status_test_write_at_cap(test, &desk_ctl_status_test_ctl, &desk_ctl_status_test_app);
}

static void t_desk_ctl_status_old_lines_without_new_facts(ctest_t *test) {
    core_buf_t out;
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    memset(&desk_ctl_status_test_app, 0, sizeof desk_ctl_status_test_app);
    desk_ctl_status_test_ctl.active_settings.site_count = 1u;
    desk_ctl_status_test_fill_site(&desk_ctl_status_test_ctl.active_settings.sites[0], 1u, "site_alpha", 10u);
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_medium, sizeof desk_ctl_status_test_medium));
    CHECK(test, desk_ctl_render_status(&desk_ctl_status_test_app, &desk_ctl_status_test_ctl, 1800000000, &out));
    CHECK(test, desk_ctl_status_test_old_order(&out, desk_ctl_status_test_old_lines,
                                               (uint32_t)(sizeof desk_ctl_status_test_old_lines /
                                                          sizeof desk_ctl_status_test_old_lines[0])));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out), "last_run_tokens_in=none\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out), "last_run_tokens_out=none\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out), "verifier_refusals_7d=0\n"));
}

static void desk_ctl_status_test_write_at_bound(ctest_t *test, desk_ctl_state *ctl, desk_app *app) {
    ports_kfs_t port;
    size_t got = 0u;
    CHECK(test, simfs_init(&desk_ctl_status_test_fs, desk_ctl_status_test_fs_mem,
                           sizeof desk_ctl_status_test_fs_mem, 4u, 16384u));
    simclock_init(&desk_ctl_status_test_clock, 5000u);
    simclock_wall_set(&desk_ctl_status_test_clock, desk_ctl_status_test_max_now_s(), 0u);
    ctl->has_status = 1u;
    ctl->status_files = simfs_port(&desk_ctl_status_test_fs);
    ctl->mono = simclock_port(&desk_ctl_status_test_clock);
    ctl->wall = simclock_wall_port(&desk_ctl_status_test_clock);
    memcpy(ctl->status_file_name, "desk.status", 11u);
    CHECK(test, desk_ctl_maybe_write_status(app, ctl, true));
    port = simfs_port(&desk_ctl_status_test_fs);
    CHECK(test, port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"),
                                   desk_ctl_status_test_file, sizeof desk_ctl_status_test_file,
                                   &got) == PORTS_KFS_OK);
    CHECK(test, got <= 8192u);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got, "sites_truncated=true\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got,
                                         "local_checks_asked=4294967295\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got,
                                         "local_checks_model=4294967295\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got,
                                         "last_run_tokens_out=18446744073709551615\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_file, got, "verifier_refusals_7d=256\n"));
}

static void t_desk_ctl_status_local_checks_after_run_two_matches_one_fallback(ctest_t *test) {
    core_buf_t out;
    verify_client_state *client;
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    CHECK(test, desk_ctl_status_test_attach(&desk_ctl_status_test_app));
    client = desk_ctl_status_test_client(&desk_ctl_status_test_app);
    CHECK(test, client != NULL);
    if (client != NULL) {
        desk_ctl_status_test_set_local(client, desk_ctl_status_test_counts_run);
    }
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_medium, sizeof desk_ctl_status_test_medium));
    CHECK(test, desk_ctl_render_status(&desk_ctl_status_test_app, &desk_ctl_status_test_ctl,
                                       1800000000, &out));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                         "local_checks_asked=3\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                         "local_checks_matched=2\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                         "local_checks_model=1\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                         "local_checks_no=0\n"));
}

static void t_desk_ctl_status_local_checks_absent_before_run(ctest_t *test) {
    core_buf_t out;
    memset(&desk_ctl_status_test_ctl, 0, sizeof desk_ctl_status_test_ctl);
    CHECK(test, desk_ctl_status_test_attach(&desk_ctl_status_test_app));
    CHECK(test, desk_ctl_status_test_client(&desk_ctl_status_test_app) != NULL);
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_medium, sizeof desk_ctl_status_test_medium));
    CHECK(test, desk_ctl_render_status(&desk_ctl_status_test_app, &desk_ctl_status_test_ctl,
                                       1800000000, &out));
    CHECK(test, !desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                          "local_checks_asked="));
    CHECK(test, !desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                          "local_checks_matched="));
    CHECK(test, !desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                          "local_checks_model="));
    CHECK(test, !desk_ctl_status_test_has(desk_ctl_status_test_medium, core_buf_len(&out),
                                          "local_checks_no="));
}

static void t_desk_ctl_status_bound_with_max_values(ctest_t *test) {
    core_buf_t out;
    bool rendered;
    size_t length;
    verify_client_state *client = NULL;
    CHECK(test, desk_ctl_status_test_prepare_bound(&client));
    CHECK(test, core_buf_init(&out, desk_ctl_status_test_status, sizeof desk_ctl_status_test_status));
    rendered = desk_ctl_render_status(&desk_ctl_status_test_app, &desk_ctl_status_test_ctl,
                                      desk_ctl_status_test_max_now_s(), &out);
    length = core_buf_len(&out);
    CHECK(test, rendered);
    CHECK(test, length <= 8192u);
    CHECK(test, length >= 4096u);
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_status, length,
                                         "sites_truncated=true\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_status, length,
                                         "local_checks_asked=4294967295\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_status, length,
                                         "last_run_tokens_in=18446744073709551615\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_status, length,
                                         "verifier_refusals_7d=256\n"));
    CHECK(test, desk_ctl_status_test_has(desk_ctl_status_test_status, length, "run_yes_run=4294967295\n"));
    desk_ctl_status_test_write_at_bound(test, &desk_ctl_status_test_ctl,
                                        &desk_ctl_status_test_app);
}

CTEST_SUITE("desk_ctl_status",
            {"desk_ctl_status_facts_known_tokens", t_desk_ctl_status_facts_known_tokens},
            {"desk_ctl_status_facts_unknown_and_zero_tokens", t_desk_ctl_status_facts_unknown_and_zero_tokens},
            {"desk_ctl_status_refusals_seven_days", t_desk_ctl_status_refusals_seven_days},
            {"desk_ctl_status_refusals_ring_capacity", t_desk_ctl_status_refusals_ring_capacity},
            {"desk_ctl_status_cap_at_max_sites", t_desk_ctl_status_cap_at_max_sites},
            {"desk_ctl_status_old_lines_without_new_facts", t_desk_ctl_status_old_lines_without_new_facts},
            {"desk_ctl_status_local_checks_after_run_two_matches_one_fallback",
             t_desk_ctl_status_local_checks_after_run_two_matches_one_fallback},
            {"desk_ctl_status_local_checks_absent_before_run", t_desk_ctl_status_local_checks_absent_before_run},
            {"desk_ctl_status_bound_with_max_values", t_desk_ctl_status_bound_with_max_values})
