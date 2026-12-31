#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/lake/sessionplay/sessionplay.h"

enum { OUT_CAP = 8192, STEPS_PER_JOB = 12 };

static const char *const PROFILES_HEAD =
    "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
    "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n";
static const char *const GIANT = "giant\t4000000000\t1000\t4000000000\t4000000000\t\t\t0\n";

typedef struct mem_out {
    char data[OUT_CAP];
    size_t len;
} mem_out;

static sessionplay_machines g_machines;
static sessionplay_profiles g_profiles;
static sessionplay_work g_work;
static sessionplay_summary g_first;
static sessionplay_summary g_second;
static mem_out g_out_a;
static mem_out g_out_b;

static bool write_mem(void *context, const char *text, size_t length) {
    mem_out *out = context;
    if (out->len + length >= OUT_CAP) return false;
    memcpy(out->data + out->len, text, length);
    out->len += length;
    out->data[out->len] = '\0';
    return true;
}

static void load_sample(const char *machines_text, const char *profiles_text) {
    (void)sessionplay_read_machines(core_str_from_cstr(machines_text), &g_machines);
    (void)sessionplay_read_profiles(core_str_from_cstr(profiles_text), &g_profiles);
}

static void t_same_seed_gives_same_bytes(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "host1\t16000\t1000\t128000\t1000000\t1000\t10000\t10\n"
        "host2\t16000\t1000\t128000\t1000000\t1000\t10000\t10\n";
    const char *profiles =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "team1\t3600\t1000000\t1000000\t5000\t0\t1800000\t100\t1000\t100\t4000\t3500\t2\t1000\t1\t30000\t1000\t2000\t500\n";
    sessionplay_out out_a = {&g_out_a, write_mem};
    sessionplay_out out_b = {&g_out_b, write_mem};
    sessionplay_input input = {&g_machines, &g_profiles, 2};
    load_sample(machines, profiles);
    g_out_a.len = 0;
    g_out_b.len = 0;
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_second), SESSIONPLAY_OK);
    CHECK(test, sessionplay_write_summary(&g_first, g_work.line, sizeof g_work.line, &out_a));
    CHECK(test, sessionplay_write_summary(&g_second, g_work.line, sizeof g_work.line, &out_b));
    CHECK_EQ_MEM(test, g_out_a.data, g_out_a.len, g_out_b.data, g_out_b.len);
    CHECK_EQ_U64(test, g_first.rows[0].sessions, 5);
    CHECK_EQ_U64(test, g_first.rows[5].sessions, 50);
    CHECK(test, strstr(g_out_a.data, "\nup to ") != NULL);
}

static void t_account_can_be_first_full(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "big1\t64000\t1000\t1000000\t10000000\t\t\t0\n";
    const char *profiles =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "tight\t3600\t1000000\t1000000\t800000\t0\t1800000\t100\t1000\t10\t2000\t2000\t0\t0\t0\t0\t0\t0\t0\n";
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    load_sample(machines, profiles);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    CHECK_EQ_U64(test, g_first.rows[0].first_full, PLACESIM_DIM_ACCOUNT);
    CHECK_EQ_U64(test, g_first.rows[0].not_ended, 0);
    CHECK_EQ_U64(test, g_first.rows[5].not_ended, 0);
    CHECK(test, g_first.rows[0].slower_percent > SESSIONPLAY_SLOWER_MAX_PERCENT);
    CHECK_EQ_U64(test, g_first.up_to, 0);
}

static void t_up_to_n_stops_when_slow_or_stopped(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "fit1\t32000\t1000\t50000\t1000000\t\t\t0\n";
    const char *profiles =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "easy\t3600\t1000000\t1000000\t1000\t0\t3600000\t100\t2000\t100\t4000\t4000\t1\t500\t0\t0\t0\t0\t0\n";
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    load_sample(machines, profiles);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    CHECK(test, g_first.up_to >= 10);
    CHECK(test, g_first.up_to < 50);
    CHECK_EQ_U64(test, g_first.rows[5].first_full, PLACESIM_DIM_MEMORY);
}

static void t_fifty_sessions_over_a_day(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "farm1\t32000\t1000\t256000\t2000000\t\t\t5\n"
        "farm2\t32000\t1000\t256000\t2000000\t\t\t5\n";
    const char *profiles =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "day_a\t3600\t1000000\t1000000\t10000\t0\t1800000\t100\t1000\t200\t4000\t3500\t3\t2000\t2\t30000\t1000\t2000\t500\n"
        "day_b\t3600\t1000000\t1000000\t10000\t1\t1800000\t100\t1000\t200\t4000\t3500\t3\t2000\t2\t30000\t1000\t2000\t500\n";
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    load_sample(machines, profiles);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    CHECK_EQ_U64(test, g_first.rows[5].stopped, 0);
    CHECK_EQ_U64(test, g_first.rows[5].not_ended, 0);
    CHECK_EQ_U64(test, g_first.up_to, 50);
    CHECK(test, g_first.rows[5].per_hour > 0);
}

static void t_stopped_session_prevents_up_to(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "farm1\t32000\t1000\t256000\t2000000\t\t\t0\n";
    const char *profiles =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "stop_a\t3600\t1000000\t1000000\t1000\t0\t1800000\t100\t1000\t10\t2000\t5000\t1\t1000\t0\t0\t0\t0\t0\n";
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    load_sample(machines, profiles);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    CHECK(test, g_first.rows[0].stopped > 0);
    CHECK_EQ_U64(test, g_first.up_to, 0);
}

static void t_zero_left_ppm_wakes_after_reset(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "big1\t64000\t1000\t1000000\t10000000\t\t\t0\n";
    const char *profiles =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "empty\t3600\t0\t1000000\t100000\t0\t1800000\t100\t1000\t10\t2000\t2000\t0\t0\t0\t0\t0\t0\t0\n";
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    load_sample(machines, profiles);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    CHECK_EQ_U64(test, g_first.rows[0].not_ended, 0);
    CHECK_EQ_U64(test, g_first.rows[5].not_ended, 0);
    CHECK_EQ_U64(test, g_first.rows[0].first_full, PLACESIM_DIM_ACCOUNT);
}

static void t_total_work_has_a_limit(ctest_t *test) {
    const char *machines =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "big1\t64000\t1000\t1000000\t10000000\t\t\t0\n";
    const char *profiles_fit =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "heavy\t3600\t1000000\t1000000\t1000\t0\t3600000\t1000000\t1000\t10\t2000\t2000\t0\t0\t0\t0\t0\t0\t0\n";
    const char *profiles_over =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "huge\t3600\t1000000\t1000000\t1000\t0\t7200000\t1000000\t1000\t10\t2000\t2000\t0\t0\t0\t0\t0\t0\t0\n";
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    load_sample(machines, profiles_fit);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
    load_sample(machines, profiles_over);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_E_LIMIT);
}

static void run_rows(ctest_t *test, const char *machine_rows, const char *profile_rows) {
    static char machines[1024];
    static char profiles[OUT_CAP];
    sessionplay_input input = {&g_machines, &g_profiles, 1};
    core_buf_t buf;
    (void)core_buf_init(&buf, machines, sizeof machines);
    core_buf_put_str(&buf, core_str_from_cstr("name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"));
    core_buf_put_str(&buf, core_str_from_cstr(machine_rows));
    CHECK_EQ_U64(test, sessionplay_read_machines(core_str_from_cstr(core_buf_cstr(&buf)), &g_machines), 0);
    (void)core_buf_init(&buf, profiles, sizeof profiles);
    core_buf_put_str(&buf, core_str_from_cstr(PROFILES_HEAD));
    core_buf_put_str(&buf, core_str_from_cstr(profile_rows));
    CHECK_EQ_U64(test, sessionplay_read_profiles(core_str_from_cstr(core_buf_cstr(&buf)), &g_profiles), 0);
    CHECK_EQ_U64(test, sessionplay_run(&g_work, &input, &g_first), SESSIONPLAY_OK);
}

static void t_an_empty_farm_makes_nobody_slower(ctest_t *test) {
    run_rows(test, GIANT,
             "long\t3600\t1000000\t1000000\t0\t0\t100000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n"
             "one\t3600\t1000000\t1000000\t0\t0\t1000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n"
             "two\t3600\t1000000\t1000000\t0\t0\t1000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n");
    for (uint32_t index = 0; index < SESSIONPLAY_LEVELS; index++) CHECK_EQ_U64(test, g_first.rows[index].slower_percent, 0);
    CHECK_EQ_U64(test, g_first.rows[0].alone_ms, 40600);
    CHECK_EQ_U64(test, g_first.up_to, 50);
    run_rows(test, GIANT, "one\t3600\t1000000\t1000000\t0\t0\t600000\t0\t1000\t0\t1000\t1000\t0\t0\t5\t450000\t0\t0\t0\n");
    for (uint32_t index = 0; index < SESSIONPLAY_LEVELS; index++) CHECK_EQ_U64(test, g_first.rows[index].slower_percent, 0);
    CHECK_EQ_U64(test, g_first.up_to, 50);
}

static void t_a_wave_waits_for_the_one_before_it(ctest_t *test) {
    const char *plain = "one\t3600\t1000000\t1000000\t0\t0\t1800000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n";
    run_rows(test, "half\t64000\t500\t5000\t1000000\t\t\t0\n", plain);
    CHECK_EQ_U64(test, g_first.rows[0].slower_percent, 0);
    CHECK_EQ_U64(test, g_first.rows[0].alone_ms, 3600000);
    CHECK_EQ_U64(test, g_first.rows[0].first_full, PLACESIM_DIM_NONE);
    CHECK_EQ_U64(test, g_first.rows[1].slower_percent, 50);
    CHECK_EQ_U64(test, g_first.up_to, 5);
}

static void t_sessions_that_block_their_builds_are_shown(ctest_t *test) {
    sessionplay_out out = {&g_out_a, write_mem};
    run_rows(test, "small\t64000\t1000\t6000\t1000000\t\t\t0\n",
             "one\t3600\t1000000\t1000000\t0\t0\t1800000\t0\t1000\t0\t1000\t1000\t0\t0\t1\t60000\t1000\t2000\t0\n");
    CHECK_EQ_U64(test, g_first.rows[0].waves, 1);
    CHECK_EQ_U64(test, g_first.rows[0].not_ended, 10);
    CHECK_EQ_U64(test, g_first.rows[0].per_hour, 0);
    CHECK_EQ_U64(test, g_first.up_to, 0);
    g_out_a.len = 0;
    CHECK(test, sessionplay_write_summary(&g_first, g_work.line, sizeof g_work.line, &out));
    CHECK(test, strstr(g_out_a.data, "\n5\t0\t0\t0\t0\t0\t10\tmemory\n") != NULL);
}

static void t_a_session_that_cannot_end_alone_is_not_compared(ctest_t *test) {
    sessionplay_out out = {&g_out_a, write_mem};
    run_rows(test, "large\t16000\t1000\t110\t1000\t\t\t0\nsmall\t16000\t1000\t55\t1000\t\t\t0\n",
             "first\t3600\t1000000\t1000000\t0\t0\t80000\t0\t60\t0\t60\t60\t0\t0\t0\t0\t0\t0\t0\n"
             "builds\t3600\t1000000\t1000000\t0\t0\t320000\t0\t50\t0\t50\t50\t0\t0\t1\t1000\t0\t63\t0\n"
             "day\t3600\t1000000\t1000000\t0\t0\t86400000\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n"
             "tiny\t3600\t1000000\t1000000\t0\t0\t80000\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n"
             "last\t3600\t1000000\t1000000\t0\t0\t80000\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    CHECK_EQ_U64(test, g_first.rows[0].uncompared, 1);
    CHECK_EQ_U64(test, g_first.rows[0].stopped, 0);
    CHECK_EQ_U64(test, g_first.rows[0].not_ended, 0);
    CHECK_EQ_U64(test, g_first.rows[0].slower_percent, 0);
    CHECK_EQ_U64(test, g_first.rows[0].alone_ms, (86400000 + 3 * 80000) / 4);
    CHECK_EQ_U64(test, g_first.up_to, 0);
    g_out_a.len = 0;
    CHECK(test, sessionplay_write_summary(&g_first, g_work.line, sizeof g_work.line, &out));
    CHECK(test, strstr(g_out_a.data, "\n5\t0\t21660000\t0\t1\t0\t0\t") != NULL);
}

static void t_a_farm_without_any_comparison_has_no_time_alone(ctest_t *test) {
    run_rows(test, "large\t1000\t1000\t98\t95\t\t\t2\nsmall\t2000\t500\t7\t41\t\t\t0\n",
             "one\t6857\t329686\t951154\t379813\t0\t2856323\t1500\t7\t14\t0\t44\t2\t58279\t1\t215730\t3000\t62\t64\n");
    CHECK_EQ_U64(test, g_first.rows[0].uncompared, 10);
    CHECK_EQ_U64(test, g_first.rows[0].alone_ms, 0);
    CHECK_EQ_U64(test, g_first.rows[0].slower_percent, 0);
    CHECK_EQ_U64(test, g_first.up_to, 0);
}

static void t_a_run_longer_than_a_window_still_ends(ctest_t *test) {
    run_rows(test, GIANT, "long\t18000\t1000000\t1000000\t300000\t0\t14400000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n");
    for (uint32_t index = 0; index < SESSIONPLAY_LEVELS; index++) CHECK_EQ_U64(test, g_first.rows[index].not_ended, 0);
    CHECK(test, g_first.rows[0].slower_percent > SESSIONPLAY_SLOWER_MAX_PERCENT);
}

static uint64_t total_jobs(const sessionplay_summary *summary, uint32_t per_session) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < SESSIONPLAY_LEVELS; index++) {
        total += (uint64_t)summary->rows[index].sessions * summary->rows[index].waves * per_session;
    }
    return total;
}

static void t_a_full_farm_ends_within_the_time_limit(ctest_t *test) {
    const char *farm =
        "first\t16000\t1000\t67108864\t1048576000\t\t\t0\n"
        "other\t16000\t1000\t67108864\t1048576000\t\t\t0\n";
    run_rows(test, farm,
             "one\t18000\t1000000\t1000000\t10000\t0\t1800000\t200\t2097152\t1048576\t6291456\t6291456\t4\t60000\t6\t"
             "120000\t8000\t12582912\t1048576\n");
    CHECK(test, g_first.rows[5].slower_percent > 100);
    CHECK(test, g_first.rows[5].waves > 1);
    CHECK(test, g_work.sim_steps <= total_jobs(&g_first, 7) * STEPS_PER_JOB);
    run_rows(test, farm,
             "one\t18000\t1000000\t1000000\t10000\t0\t300000\t200\t1048576\t1048576\t4194304\t4194304\t4\t10000\t4\t"
             "30000\t8000\t8388608\t1048576\n");
    CHECK(test, g_first.rows[5].slower_percent > 100);
    CHECK_EQ_U64(test, g_first.rows[5].not_ended, 0);
    CHECK(test, g_work.sim_steps <= total_jobs(&g_first, 5) * STEPS_PER_JOB);
}

static void t_tight_accounts_on_a_fast_machine_end_within_the_time_limit(ctest_t *test) {
    static char rows[OUT_CAP];
    core_buf_t buf;
    (void)core_buf_init(&buf, rows, sizeof rows);
    for (uint32_t index = 0; index < 25; index++) {
        core_buf_put_u64(&buf, index);
        core_buf_put_str(&buf, core_str_from_cstr("\t18000\t999999\t999999\t200000\t0\t36000000\t100\t1000\t0\t1000\t1000\t0\t0\t16\t"
                                                  "60000\t1000\t1000\t0\n"));
    }
    run_rows(test, "fast\t64000\t2000\t1000000000\t1000000000\t\t\t0\n", core_buf_cstr(&buf));
    CHECK_EQ_U64(test, g_first.rows[5].first_full, PLACESIM_DIM_ACCOUNT);
    CHECK_EQ_U64(test, g_first.rows[5].not_ended, 0);
    CHECK(test, g_work.sim_steps <= total_jobs(&g_first, 17) * STEPS_PER_JOB);
}

static void t_the_account_goes_on_from_wave_to_wave(ctest_t *test) {
    run_rows(test, GIANT, "day\t86400\t1000000\t1000000\t100000\t0\t1800000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n");
    CHECK_EQ_U64(test, g_first.rows[0].waves, 5);
    CHECK_EQ_U64(test, g_first.rows[0].first_full, PLACESIM_DIM_ACCOUNT);
    CHECK_EQ_U64(test, g_first.rows[0].per_hour, 1);
}

static void t_waves_stop_at_the_most_jobs(ctest_t *test) {
    run_rows(test, GIANT, "one\t3600\t1000000\t1000000\t0\t0\t1000\t0\t1000\t0\t1000\t1000\t0\t0\t0\t0\t0\t0\t0\n");
    CHECK_EQ_U64(test, g_first.rows[0].waves, SESSIONPLAY_LEVEL_JOBS / 5);
    CHECK_EQ_U64(test, g_first.rows[5].waves, SESSIONPLAY_LEVEL_JOBS / 50);
}

CTEST_SUITE("sessionplay_run",
            {"same_seed_gives_same_bytes", t_same_seed_gives_same_bytes},
            {"account_can_be_first_full", t_account_can_be_first_full},
            {"up_to_n_stops_when_slow_or_stopped", t_up_to_n_stops_when_slow_or_stopped},
            {"fifty_sessions_over_a_day", t_fifty_sessions_over_a_day},
            {"stopped_session_prevents_up_to", t_stopped_session_prevents_up_to},
            {"zero_left_ppm_wakes_after_reset", t_zero_left_ppm_wakes_after_reset},
            {"total_work_has_a_limit", t_total_work_has_a_limit},
            {"an_empty_farm_makes_nobody_slower", t_an_empty_farm_makes_nobody_slower},
            {"a_wave_waits_for_the_one_before_it", t_a_wave_waits_for_the_one_before_it},
            {"sessions_that_block_their_builds_are_shown", t_sessions_that_block_their_builds_are_shown},
            {"a_session_that_cannot_end_alone_is_not_compared", t_a_session_that_cannot_end_alone_is_not_compared},
            {"a_farm_without_any_comparison_has_no_time_alone", t_a_farm_without_any_comparison_has_no_time_alone},
            {"a_run_longer_than_a_window_still_ends", t_a_run_longer_than_a_window_still_ends},
            {"a_full_farm_ends_within_the_time_limit", t_a_full_farm_ends_within_the_time_limit},
            {"tight_accounts_on_a_fast_machine_end_within_the_time_limit", t_tight_accounts_on_a_fast_machine_end_within_the_time_limit},
            {"the_account_goes_on_from_wave_to_wave", t_the_account_goes_on_from_wave_to_wave},
            {"waves_stop_at_the_most_jobs", t_waves_stop_at_the_most_jobs})
