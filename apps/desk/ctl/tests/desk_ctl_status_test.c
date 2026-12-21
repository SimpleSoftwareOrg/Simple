#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "ctest/ctest.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    DESK_CTL_STATUS_TEST_BUF_BYTES = 8192
};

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

static bool desk_ctl_status_test_has(const char *text, size_t text_len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || text_len < needle_len) return false;
    for (size_t pos = 0u; pos + needle_len <= text_len; pos++) {
        if (memcmp(text + pos, needle, needle_len) == 0) return true;
    }
    return false;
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

static void t_desk_ctl_status_refusal_stop_name(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STOP_VERIFIER_REFUSED, 10u);
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(WORK_STOP_VERIFIER_REFUSED), "verifier_refused");
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(9u), "vm_gone");
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(11u), "unknown");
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

CTEST_SUITE("desk_ctl_status",
            {"desk_ctl_status_facts_known_tokens", t_desk_ctl_status_facts_known_tokens},
            {"desk_ctl_status_facts_unknown_and_zero_tokens", t_desk_ctl_status_facts_unknown_and_zero_tokens},
            {"desk_ctl_status_refusal_stop_name", t_desk_ctl_status_refusal_stop_name},
            {"desk_ctl_status_refusals_seven_days", t_desk_ctl_status_refusals_seven_days},
            {"desk_ctl_status_refusals_ring_capacity", t_desk_ctl_status_refusals_ring_capacity},
            {"desk_ctl_status_cap_at_max_sites", t_desk_ctl_status_cap_at_max_sites},
            {"desk_ctl_status_old_lines_without_new_facts", t_desk_ctl_status_old_lines_without_new_facts})
