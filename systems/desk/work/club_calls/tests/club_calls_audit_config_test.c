#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

static club_calls_bench club_calls_audit_config_bench;
static char club_calls_audit_config_host[WORK_CLUB_HOST_MAX + 2u];
static char club_calls_audit_config_path[WORK_CLUB_PATH_MAX + 2u];
static char club_calls_audit_config_secret[WORK_CLUB_SECRET_MAX + 2u];
static unsigned char club_calls_audit_config_pack[WORK_CLUB_CONFIG_TAIL_MAX + 64u];

static void club_calls_audit_fill_host(char *out, uint16_t len) {
    uint16_t position = 0u;
    uint16_t label_len = 0u;
    while (position < len) {
        if (label_len == 63u && len - position > 1u) {
            out[position] = '.';
            position += 1u;
            label_len = 0u;
            continue;
        }
        out[position] = 'a';
        position += 1u;
        label_len += 1u;
    }
}

static void club_calls_audit_fill_char(char *out, uint16_t len, char fill) {
    for (uint16_t index = 0u; index < len; index++) out[index] = fill;
}

static work_club_config_set club_calls_audit_base_header(void) {
    return (work_club_config_set){.lease_renew_s = 60u, .report_backoff_base_s = 5u,
                                  .report_backoff_max_s = 300u, .host_bytes = 17u, .path_bytes = 4u,
                                  .secret_name_bytes = 15u, .budget_ms = 5000u};
}

static club_calls_config_text club_calls_audit_base_parts(void) {
    return (club_calls_config_text){.host = core_str_from_cstr("club.test.example"),
                                    .path = core_str_from_cstr("/mcp"),
                                    .secret_name = core_str_from_cstr("DESK_CLUB_TOKEN")};
}

static evtest_rc club_calls_audit_send_config(club_calls_bench *bench,
                                              const work_club_config_set *header,
                                              const club_calls_config_text *parts, bool stored) {
    unsigned char *buffer = bench->work_buf;
    uint32_t offset = (uint32_t)sizeof *header;
    memcpy(buffer, header, sizeof *header);
    if (header->host_bytes > 0u) memcpy(buffer + offset, parts->host.ptr, header->host_bytes);
    offset += header->host_bytes;
    if (header->path_bytes > 0u) memcpy(buffer + offset, parts->path.ptr, header->path_bytes);
    offset += header->path_bytes;
    if (header->secret_name_bytes > 0u) memcpy(buffer + offset, parts->secret_name.ptr, header->secret_name_bytes);
    offset += header->secret_name_bytes;
    if (stored) return club_calls_audit_step_stored(bench, WORK_CLUB_CONFIG_SET, buffer, offset);
    return club_calls_audit_step_checked(bench, WORK_CLUB_CONFIG_SET, buffer, offset);
}

static void club_calls_audit_expect_config_refused(ctest_t *test, const work_club_config_set *header,
                                                   const club_calls_config_text *parts) {
    CHECK(test, club_calls_bench_open(&club_calls_audit_config_bench));
    club_calls_audit_save_state(&club_calls_audit_config_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_config(&club_calls_audit_config_bench, header, parts, true), EVTEST_OK);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_config_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_config_bench.kit.bench), 0u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.configured, 0u);
}

static void club_calls_audit_expect_config_invalid(ctest_t *test, const work_club_config_set *header,
                                                   const club_calls_config_text *parts) {
    CHECK(test, club_calls_bench_open(&club_calls_audit_config_bench));
    club_calls_audit_save_state(&club_calls_audit_config_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_config(&club_calls_audit_config_bench, header, parts, false), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_config_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_config_bench.kit.bench), 0u);
}

static void club_calls_audit_expect_config_accepted(ctest_t *test, const work_club_config_set *header,
                                                    const club_calls_config_text *parts) {
    CHECK(test, club_calls_bench_open(&club_calls_audit_config_bench));
    CHECK_EQ_I64(test, club_calls_audit_send_config(&club_calls_audit_config_bench, header, parts, false), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.configured, 1u);
}

static void t_club_calls_audit_config_host_accepts_253_refuses_254(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    club_calls_audit_fill_host(club_calls_audit_config_host, 254u);
    header.host_bytes = 253u;
    parts.host = (core_str_t){club_calls_audit_config_host, 253u};
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.host_bytes, 253u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.host[252], 'a');
    header.host_bytes = 254u;
    parts.host.len = 254u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_path_accepts_64_refuses_65(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    club_calls_audit_config_path[0] = '/';
    club_calls_audit_fill_char(club_calls_audit_config_path + 1u, 64u, 'a');
    header.path_bytes = 64u;
    parts.path = (core_str_t){club_calls_audit_config_path, 64u};
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.path_bytes, 64u);
    header.path_bytes = 65u;
    parts.path.len = 65u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_secret_name_accepts_64_refuses_65(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    club_calls_audit_fill_char(club_calls_audit_config_secret, 65u, 'a');
    header.secret_name_bytes = 64u;
    parts.secret_name = (core_str_t){club_calls_audit_config_secret, 64u};
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.secret_name_bytes, 64u);
    header.secret_name_bytes = 65u;
    parts.secret_name.len = 65u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_budget_accepts_15000_refuses_15001(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    header.budget_ms = 15000u;
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.budget_ms, 15000u);
    header.budget_ms = 15001u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_renew_accepts_7200_refuses_7201(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    header.lease_renew_s = 7200u;
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.lease_renew_s, 7200u);
    header.lease_renew_s = 7201u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_backoff_base_accepts_600_refuses_601(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    header.report_backoff_base_s = 600u;
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.report_backoff_base_s, 600u);
    header.report_backoff_base_s = 601u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_backoff_max_accepts_3600_refuses_3601(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    header.report_backoff_max_s = 3600u;
    club_calls_audit_expect_config_accepted(test, &header, &parts);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_config_bench)->config.report_backoff_max_s, 3600u);
    header.report_backoff_max_s = 3601u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    club_calls_audit_expect_config_invalid(test, &header, &parts);
}

static void t_club_calls_audit_config_refuses_bad_text_and_tail(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    parts.host = core_str_from_cstr("bad host");
    header.host_bytes = 8u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    parts = club_calls_audit_base_parts();
    parts.path = core_str_from_cstr("mcp");
    header = club_calls_audit_base_header();
    header.path_bytes = 3u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    parts = club_calls_audit_base_parts();
    parts.secret_name = core_str_from_cstr("bad secret!");
    header = club_calls_audit_base_header();
    header.secret_name_bytes = 11u;
    club_calls_audit_expect_config_refused(test, &header, &parts);
    parts = club_calls_audit_base_parts();
    parts.path = core_str_from_cstr("/a\\b");
    header = club_calls_audit_base_header();
    club_calls_audit_expect_config_refused(test, &header, &parts);
}

static void t_club_calls_audit_config_short_tail_is_invalid_at_boundary(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    unsigned char *buffer = club_calls_audit_config_bench.work_buf;
    uint32_t total = (uint32_t)sizeof header + header.host_bytes + header.path_bytes + header.secret_name_bytes - 1u;
    memcpy(buffer, &header, sizeof header);
    memset(buffer + sizeof header, 'a', total - (uint32_t)sizeof header);
    CHECK(test, club_calls_bench_open(&club_calls_audit_config_bench));
    club_calls_audit_save_state(&club_calls_audit_config_bench);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_config_bench, WORK_CLUB_CONFIG_SET,
                                                     buffer, total), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_config_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_config_bench.kit.bench), 0u);
}

static void t_club_calls_audit_pack_config_refuses_null_bounds_mismatch_and_room(ctest_t *test) {
    work_club_config_set header = club_calls_audit_base_header();
    club_calls_config_text parts = club_calls_audit_base_parts();
    uint32_t expected = 24u + 17u + 4u + 15u;
    CHECK_EQ_U64(test, club_calls_pack_config(NULL, &parts, club_calls_audit_config_pack,
                                              sizeof club_calls_audit_config_pack), 0u);
    CHECK_EQ_U64(test, club_calls_pack_config(&header, NULL, club_calls_audit_config_pack,
                                              sizeof club_calls_audit_config_pack), 0u);
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, NULL, sizeof club_calls_audit_config_pack), 0u);
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, club_calls_audit_config_pack, expected - 1u), 0u);
    header.host_bytes = 0u;
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, club_calls_audit_config_pack, 512u), 0u);
    header = club_calls_audit_base_header();
    parts.host.len = 16u;
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, club_calls_audit_config_pack, 512u), 0u);
    parts = club_calls_audit_base_parts();
    parts.path.ptr = NULL;
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, club_calls_audit_config_pack, 512u), 0u);
    parts = club_calls_audit_base_parts();
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, club_calls_audit_config_pack, 512u), expected);
    CHECK_EQ_U64(test, club_calls_pack_config(&header, &parts, club_calls_audit_config_pack, expected), expected);
}

static void t_club_calls_audit_backoff_grows_to_cap(ctest_t *test) {
    static const uint32_t delays[] = {5u, 10u, 20u, 40u, 80u, 160u, 300u, 300u};
    static club_calls_config config = {.report_backoff_base_s = 5u, .report_backoff_max_s = 300u};
    static club_calls_config maximum = {.report_backoff_base_s = 600u, .report_backoff_max_s = 3600u};
    static club_calls_config base_only = {.report_backoff_base_s = 600u, .report_backoff_max_s = 0u};
    for (uint32_t index = 0u; index < sizeof delays / sizeof delays[0]; index++) {
        CHECK_EQ_U64(test, club_calls_backoff_delay(&config, index), delays[index]);
    }
    CHECK_EQ_U64(test, club_calls_backoff_delay(&maximum, 0u), 600u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&maximum, 1u), 1200u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&maximum, 2u), 2400u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&maximum, 3u), 3600u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&maximum, 20u), 3600u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(&base_only, 5u), 600u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(NULL, 0u), 5u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(NULL, 5u), 160u);
    CHECK_EQ_U64(test, club_calls_backoff_delay(NULL, 6u), 300u);
}

static void t_club_calls_audit_hours_allow_refuses_out_of_range(ctest_t *test) {
    static club_calls_state state = {.hours_enabled = 1u, .work_start_min = 1440u, .work_end_min = 60u};
    CHECK(test, club_calls_hours_allow(NULL, 0));
    CHECK(test, !club_calls_hours_allow(&state, 0));
    state.work_start_min = 60u;
    state.work_end_min = 1440u;
    CHECK(test, !club_calls_hours_allow(&state, 0));
    state.work_start_min = 60u;
    state.work_end_min = 60u;
    CHECK(test, club_calls_hours_allow(&state, 0));
    state.work_start_min = 1200u;
    state.work_end_min = 60u;
    CHECK(test, club_calls_hours_allow(&state, 0));
    CHECK(test, !club_calls_hours_allow(&state, INT64_C(600000000000000)));
    state.hours_enabled = 0u;
    CHECK(test, club_calls_hours_allow(&state, INT64_C(600000000000000)));
}

CTEST_SUITE("club_calls_audit_config",
            {"club_calls_audit_config_host_accepts_253_refuses_254",
             t_club_calls_audit_config_host_accepts_253_refuses_254},
            {"club_calls_audit_config_path_accepts_64_refuses_65",
             t_club_calls_audit_config_path_accepts_64_refuses_65},
            {"club_calls_audit_config_secret_name_accepts_64_refuses_65",
             t_club_calls_audit_config_secret_name_accepts_64_refuses_65},
            {"club_calls_audit_config_budget_accepts_15000_refuses_15001",
             t_club_calls_audit_config_budget_accepts_15000_refuses_15001},
            {"club_calls_audit_config_renew_accepts_7200_refuses_7201",
             t_club_calls_audit_config_renew_accepts_7200_refuses_7201},
            {"club_calls_audit_config_backoff_base_accepts_600_refuses_601",
             t_club_calls_audit_config_backoff_base_accepts_600_refuses_601},
            {"club_calls_audit_config_backoff_max_accepts_3600_refuses_3601",
             t_club_calls_audit_config_backoff_max_accepts_3600_refuses_3601},
            {"club_calls_audit_config_refuses_bad_text_and_tail",
             t_club_calls_audit_config_refuses_bad_text_and_tail},
            {"club_calls_audit_config_short_tail_is_invalid_at_boundary",
             t_club_calls_audit_config_short_tail_is_invalid_at_boundary},
            {"club_calls_audit_pack_config_refuses_null_bounds_and_room",
             t_club_calls_audit_pack_config_refuses_null_bounds_mismatch_and_room},
            {"club_calls_audit_backoff_grows_to_cap", t_club_calls_audit_backoff_grows_to_cap},
            {"club_calls_audit_hours_allow_refuses_out_of_range",
             t_club_calls_audit_hours_allow_refuses_out_of_range})
