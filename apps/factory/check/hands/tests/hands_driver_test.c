#include <string.h>

#include "apps/factory/check/hands/tests/hands_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/proc/proc.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    DRV_TEST_EVENT_CAP = 524288,
    DRV_TEST_BLOB_CAP = 262144,
    DRV_TEST_MEM_CAP = 524288,
    DRV_TEST_GROUP = 131072,
    DRV_TEST_KINDS = 32,
    DRV_TEST_REFS = 32,
    DRV_TEST_INST = 4,
    DRV_TEST_ASK_START = EV_SCOPE_KINDS,
    DRV_TEST_IN_STARTED = EV_SCOPE_KINDS + 1,
    DRV_TEST_IN_EXITED = EV_SCOPE_KINDS + 2,
    DRV_TEST_IN_KILLED = EV_SCOPE_KINDS + 3,
    DRV_TEST_IN_TIMED_OUT = EV_SCOPE_KINDS + 4,
    DRV_TEST_IN_UNKNOWN = EV_SCOPE_KINDS + 5,
    DRV_TEST_IN_REFUSED = EV_SCOPE_KINDS + 6,
    DRV_TEST_IN_OUTPUT = EV_SCOPE_KINDS + 7,
    DRV_TEST_IN_BLOB = EV_SCOPE_KINDS + 8,
    DRV_TEST_ASK_KILL = EV_SCOPE_KINDS + 9,
    DRV_TEST_CAP_LIST = 40
};

typedef struct drv_record {
    bool called;
    bool truncated;
    uint32_t argv_count;
    uint32_t env_count;
    uint64_t mem_limit;
    uint64_t cpu_sec_limit;
    uint64_t nproc_limit;
    char path[512];
    char cwd[128];
    char argv[DRV_TEST_CAP_LIST][PROCD_TEMPLATE_BYTES];
    char env[DRV_TEST_CAP_LIST][PROCD_TEMPLATE_BYTES];
} drv_record;

static drv_record rec;
static procd driver;
static evhost host;
static drvloop loop;
static blobs store;
static blobs_windows windows;
static simfs_t event_fs;
static simfs_t blob_fs;
static simclock_t sim_clock;
static simrng_t sim_rng;
static rawfile_guard guard;
static factory_programs programs;
static hands_filled filled;
static hands_kit_args wish_args;
static _Alignas(16) unsigned char event_mem[DRV_TEST_EVENT_CAP + 65536];
static _Alignas(16) unsigned char blob_mem[DRV_TEST_BLOB_CAP + 65536];
static _Alignas(8) unsigned char host_mem[DRV_TEST_MEM_CAP];
static _Alignas(8) unsigned char scratch[64];
static unsigned char start_payload[8192];
static evplan_kind plan_kinds[DRV_TEST_KINDS];
static evplan_ref plan_refs[DRV_TEST_REFS];
static evplan_instance plan_inst[DRV_TEST_INST];

static int64_t rec_zero(void *ctx) {
    (void)ctx;
    return 100;
}

static int64_t rec_pipe(void *ctx, int32_t fds[2], int32_t flags) {
    (void)ctx;
    (void)flags;
    fds[0] = 10;
    fds[1] = 11;
    return 0;
}

static int64_t rec_fork(void *ctx) {
    (void)ctx;
    return 0;
}

static void copy_vec(char *const src[], char dst[DRV_TEST_CAP_LIST][PROCD_TEMPLATE_BYTES], uint32_t *count) {
    *count = 0u;
    while (src != NULL && src[*count] != NULL && *count < DRV_TEST_CAP_LIST) {
        size_t len = strlen(src[*count]);
        if (len >= PROCD_TEMPLATE_BYTES) {
            rec.truncated = true;
            len = PROCD_TEMPLATE_BYTES - 1u;
        }
        memcpy(dst[*count], src[*count], len);
        dst[*count][len] = '\0';
        (*count)++;
    }
    if (src != NULL && src[*count] != NULL) rec.truncated = true;
}

static void copy_text(const char *src, char *dst, size_t cap) {
    size_t len = src == NULL ? 0u : strlen(src);
    if (len >= cap) len = cap - 1u;
    if (len > 0u) memcpy(dst, src, len);
    dst[len] = '\0';
}

static int64_t rec_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    (void)ctx;
    rec.called = true;
    copy_text(path, rec.path, sizeof rec.path);
    copy_vec(argv, rec.argv, &rec.argv_count);
    copy_vec(envp, rec.env, &rec.env_count);
    return 42;
}

static int64_t rec_sig_default(void *ctx, int32_t sig) { (void)ctx; (void)sig; return 0; }
static int64_t rec_getrlimit(void *ctx, int32_t res, struct rlimit *lim) { (void)ctx; (void)res; (void)lim; return 0; }
static int64_t rec_setrlimit(void *ctx, int32_t res, const struct rlimit *lim) {
    (void)ctx;
    if (lim == NULL) return 0;
    if (res == RLIMIT_AS) rec.mem_limit = lim->rlim_cur;
    else if (res == RLIMIT_CPU) rec.cpu_sec_limit = lim->rlim_cur;
    else if (res == RLIMIT_NPROC) rec.nproc_limit = lim->rlim_cur;
    return 0;
}
static int64_t rec_kill(void *ctx, int64_t pid, int32_t sig) { (void)ctx; (void)pid; (void)sig; return 0; }
static int64_t rec_wait4(void *ctx, int64_t pid, int32_t opt, pproc_wait_t *out) {
    (void)ctx; (void)pid; (void)opt;
    memset(out, 0, sizeof *out);
    return 42;
}
static int64_t rec_close(void *ctx, int64_t desc) { (void)ctx; (void)desc; return 0; }
static int64_t rec_close_range(void *ctx, uint32_t first, uint32_t last, int32_t flags) {
    (void)ctx; (void)first; (void)last; (void)flags;
    return 0;
}
static int64_t rec_fcntl(void *ctx, int32_t desc, int32_t cmd, int32_t arg) { (void)ctx; (void)desc; (void)cmd; (void)arg; return 0; }
static int64_t rec_dup2(void *ctx, int64_t old_fd, int64_t new_fd) { (void)ctx; (void)old_fd; (void)new_fd; return 0; }
static int64_t rec_fchdir(void *ctx, int32_t desc) { (void)ctx; (void)desc; return 0; }
static int64_t rec_open(void *ctx, const char *path, int32_t flags, int32_t mode) { (void)ctx; (void)path; (void)flags; (void)mode; return 5; }
static int64_t rec_exit(void *ctx, int32_t code) { (void)ctx; (void)code; return 0; }
static int64_t rec_write(void *ctx, int32_t desc, const void *buf, size_t len) { (void)ctx; (void)desc; (void)buf; return (int64_t)len; }
static int64_t rec_read(void *ctx, int32_t desc, void *buf, size_t cap) { (void)ctx; (void)desc; (void)buf; (void)cap; return 0; }
static int64_t rec_setpgid(void *ctx, int64_t pid, int64_t pgid) { (void)ctx; (void)pid; (void)pgid; return 0; }
static int64_t rec_prctl(void *ctx, int32_t opt, int64_t arg) { (void)ctx; (void)opt; (void)arg; return 0; }
static int64_t rec_waitid(void *ctx, int64_t id_type, int64_t identifier, int32_t opt) { (void)ctx; (void)id_type; (void)identifier; (void)opt; return 0; }
static int64_t rec_pidfd(void *ctx, int64_t pid, int32_t flags) { (void)ctx; (void)pid; (void)flags; return 9; }

static const pproc_sys_t rec_sys = {
    .getpid = rec_zero, .getppid = rec_zero, .pipe2 = rec_pipe, .fork = rec_fork, .execve = rec_execve,
    .exit = rec_exit, .close = rec_close, .close_range = rec_close_range, .getrlimit = rec_getrlimit,
    .setrlimit = rec_setrlimit,
    .fcntl = rec_fcntl, .read = rec_read, .write = rec_write, .open = rec_open, .dup2 = rec_dup2,
    .fchdir = rec_fchdir, .setpgid = rec_setpgid, .prctl = rec_prctl, .sigprocmask_reset = rec_zero,
    .sigaction_default = rec_sig_default, .kill = rec_kill, .wait4 = rec_wait4, .waitid = rec_waitid,
    .pidfd_open = rec_pidfd};

static int64_t rec_scan(void *ctx, const char *tag, pproc_found_t *found, uint32_t cap) {
    (void)ctx;
    (void)tag;
    (void)found;
    (void)cap;
    return 0;
}

static int64_t rec_open_dir(void *ctx, const char *handle, size_t len) {
    (void)ctx;
    if (len >= sizeof rec.cwd) len = sizeof rec.cwd - 1u;
    if (handle != NULL && len > 0u) memcpy(rec.cwd, handle, len);
    rec.cwd[len] = '\0';
    return 3;
}

static void rec_close_dir(void *ctx, int64_t desc) {
    (void)ctx;
    (void)desc;
}

static void drv_nop_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static uint64_t drv_mod_state;

static const ev_field drv_u64_field[] = {{.name = "val", .scalar = EV_U64, .offset = 0, .count = 1}};
static const ev_entry drv_ask_entry = {.name = "drv.ask", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = 8, .fields = drv_u64_field, .field_count = 1};
static const ev_entry *const drv_entries[] = {&drv_ask_entry};
static const ev_catalog drv_catalog = {.name = "drvsys.drv", .scope = 1, .entries = drv_entries, .entry_count = 1};
static const ev_fold drv_folds[] = {{.kind = DRV_TEST_ASK_START, .least = 8, .entry = &drv_ask_entry, .fold = drv_nop_fold}};
static const ev_selector drv_sels[] = {{.name = "drv.state", .offset = 0, .bytes = sizeof drv_mod_state, .folds = drv_folds, .fold_count = 1}};
static const ev_module drv_mod = {.name = "drv.mod", .selectors = drv_sels, .selector_count = 1,
                                  .state_bytes = sizeof drv_mod_state};
static const ev_instance drv_inst[] = {{.module = &drv_mod, .state = &drv_mod_state, .state_bytes = sizeof drv_mod_state}};
static const ev_subsystem drv_sub[] = {{.name = "drv", .catalog = &drv_catalog, .instances = drv_inst, .instance_count = 1}};
static const ev_kind_ref drv_inputs[] = {{.kind = DRV_TEST_ASK_START, .entry = &drv_ask_entry}};
static const ev_system drv_sys = {.name = "drvsys", .subsystems = drv_sub, .subsystem_count = 1,
                                  .inputs = drv_inputs, .input_count = 1, .inbox_bytes = 4096,
                                  .inbox_inputs = 4, .step_bytes = 1024};
static const ev_system *const drv_systems[] = {&drv_sys};
static const ev_application drv_app = {.name = "handsdrv", .systems = drv_systems, .system_count = 1};

static ports_lock_err_t drv_lock_ok(void *ctx, core_str_t key, uint64_t deadline) {
    (void)ctx;
    (void)key;
    (void)deadline;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t drv_lock_rel(void *ctx) {
    (void)ctx;
    return PORTS_LOCK_OK;
}

static bool drv_lock_held(void *ctx) {
    (void)ctx;
    return true;
}

static void setup_sim(void) {
    guard.poisoned = false;
    (void)simfs_init(&event_fs, (simfs_storage){event_mem, sizeof event_mem}, 4u, DRV_TEST_EVENT_CAP);
    (void)simfs_init(&blob_fs, (simfs_storage){blob_mem, sizeof blob_mem}, 8u, DRV_TEST_BLOB_CAP);
    simclock_init(&sim_clock, 1000u);
    simrng_seed(&sim_rng, 7u);
    memset(&host, 0, sizeof host);
    memset(&loop, 0, sizeof loop);
}

static evhost_config make_host_cfg(void) {
    static const ports_lock_ops_t lock_ops = {.acquire = drv_lock_ok, .release = drv_lock_rel, .held = drv_lock_held};
    return (evhost_config){
        .application = &drv_app, .files = simfs_port(&event_fs), .file_name = core_str_from_cstr("ev"),
        .lock = {.ops = &lock_ops, .ctx = NULL}, .lock_key = core_str_from_cstr("lk"),
        .wall = simclock_wall_port(&sim_clock), .random = simrng_port(&sim_rng),
        .outlet = {.context = &loop, .deliver = drvloop_deliver}, .guard = &guard,
        .tables = {.kinds = plan_kinds, .kind_cap = DRV_TEST_KINDS, .refs = plan_refs, .ref_cap = DRV_TEST_REFS,
                   .instances = plan_inst, .instance_cap = DRV_TEST_INST},
        .memory = {.bytes = host_mem, .size = sizeof host_mem}, .scratch = scratch, .scratch_bytes = sizeof scratch,
        .group_bytes = DRV_TEST_GROUP, .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512,
        .group_steps = 4, .refusal_limit = 8, .reserve_bytes = 65536};
}

static const procd_dirs_ops rec_dirs_ops = {.open_dir = rec_open_dir, .close_dir = rec_close_dir};
static const procd_scan_ops rec_scan_ops = {rec_scan};

static procd_config make_procd_cfg(const procd_program *rows, uint32_t row_count) {
    return (procd_config){
        .host = &host, .mono = simclock_port(&sim_clock), .sys = &rec_sys,
        .dirs = {.ops = &rec_dirs_ops, .ctx = NULL},
        .store = &store, .programs = rows, .work_root = hands_work_root(), .program_count = row_count,
        .kinds = {.system = 0, .start_wanted = DRV_TEST_ASK_START, .kill_wanted = DRV_TEST_ASK_KILL,
                  .started = DRV_TEST_IN_STARTED,
                  .exited = DRV_TEST_IN_EXITED, .killed = DRV_TEST_IN_KILLED, .timed_out = DRV_TEST_IN_TIMED_OUT,
                  .unknown = DRV_TEST_IN_UNKNOWN, .start_refused = DRV_TEST_IN_REFUSED,
                  .output_stored = DRV_TEST_IN_OUTPUT, .blob_stored = DRV_TEST_IN_BLOB},
        .scan = &rec_scan_ops};
}

static int64_t start_with_rows(const procd_program *rows, uint32_t row_count) {
    static const blobs_kinds bkinds[1] = {{.system = 0, .stored_kind = DRV_TEST_IN_BLOB, .stored_only = true}};
    static blobs_config bcfg;
    static procd_config pcfg;
    static evhost_config hcfg;
    static drv drivers[2];
    static drvloop_config lcfg;
    evhost_rc open_rc;
    setup_sim();
    bcfg = (blobs_config){.host = &host, .files = simfs_port(&blob_fs), .kinds = bkinds, .kind_count = 1,
                          .windows = &windows};
    if (!blobs_init(&store, &bcfg)) return 1;
    pcfg = make_procd_cfg(rows, row_count);
    if (!procd_init(&driver, &pcfg)) return 2;
    drivers[0] = procd_driver(&driver);
    drivers[1] = blobs_driver(&store);
    lcfg = (drvloop_config){.host = &host, .mono = simclock_port(&sim_clock), .drivers = drivers, .driver_count = 2};
    if (!drvloop_init(&loop, &lcfg)) return 3;
    hcfg = make_host_cfg();
    open_rc = evhost_open(&host, &hcfg, NULL);
    return open_rc == EVHOST_OK ? 0 : 100 + open_rc;
}

static bool capture_program(const procd_program *row, uint64_t run_id, uint32_t variant) {
    drv port = procd_driver(&driver);
    drv_turn turn = {.starts = evhost_starts(&host)};
    uint32_t len;
    evhost_delivery delivery;
    memset(&rec, 0, sizeof rec);
    hands_kit_make_args(row, run_id, variant, &wish_args);
    const hands_kit_start_spec spec = {run_id, row->name, "work", NULL, &wish_args};
    len = hands_kit_pack_start(start_payload, sizeof start_payload, &spec);
    if (len == 0u) return false;
    delivery = (evhost_delivery){.system = 0, .head = {.len = len, .kind = DRV_TEST_ASK_START, .seq = run_id},
                                 .payload = start_payload};
    if (!port.ops->take(port.self, &delivery)) return false;
    port.ops->turn(port.self, &turn);
    return rec.called;
}

static bool drv_vec_matches(char *const left[], const char right[DRV_TEST_CAP_LIST][PROCD_TEMPLATE_BYTES], uint32_t count) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (strcmp(left[idx], right[idx]) != 0) return false;
    }
    return true;
}

static bool drv_matches_all(const hands_filled *actual, const drv_record *seen, const char *cwd) {
    uint64_t want_cpu = actual->cpu_default_ms / 1000u + (actual->cpu_default_ms % 1000u != 0u ? 1u : 0u);
    if (strcmp(actual->argv[0], seen->path) != 0 || strcmp(cwd, seen->cwd) != 0) return false;
    if (actual->mem_default_bytes != seen->mem_limit || want_cpu != seen->cpu_sec_limit) return false;
    if (actual->nproc_limit != seen->nproc_limit) return false;
    if (actual->arg_count != seen->argv_count || actual->env_count != seen->env_count) return false;
    return drv_vec_matches(actual->argv, seen->argv, actual->arg_count) &&
           drv_vec_matches(actual->envp, seen->env, actual->env_count);
}

static void check_matches(ctest_t *test, const procd_program *row, uint64_t run_id) {
    hands_wish wish = {.program = row->name, .program_bytes = hands_u32_of(strlen(row->name)), .arg_count = wish_args.count,
                       .args_bytes = wish_args.used, .args = wish_args.bytes, .work_root = hands_work_root(),
                       .run_id = run_id, .normalize_run = false};
    uint64_t want_cpu;
    CHECK_EQ_I64(test, hands_fill_row(row, &wish, &filled), HANDS_OK);
    CHECK(test, !rec.truncated);
    want_cpu = filled.cpu_default_ms / 1000u + (filled.cpu_default_ms % 1000u != 0u ? 1u : 0u);
    CHECK_EQ_STR(test, filled.argv[0], rec.path);
    CHECK_EQ_STR(test, "work", rec.cwd);
    CHECK_EQ_U64(test, filled.mem_default_bytes, rec.mem_limit);
    CHECK_EQ_U64(test, want_cpu, rec.cpu_sec_limit);
    CHECK_EQ_U64(test, filled.nproc_limit, rec.nproc_limit);
    CHECK_EQ_U64(test, filled.arg_count, rec.argv_count);
    for (uint32_t idx = 0u; idx < filled.arg_count && idx < rec.argv_count; idx++) {
        CHECK_EQ_STR(test, filled.argv[idx], rec.argv[idx]);
    }
    CHECK_EQ_U64(test, filled.env_count, rec.env_count);
    for (uint32_t idx = 0u; idx < filled.env_count && idx < rec.env_count; idx++) {
        CHECK_EQ_STR(test, filled.envp[idx], rec.env[idx]);
    }
}

static void t_matches_real_procd_for_every_program(ctest_t *test) {
    CHECK(test, hands_default_programs(&programs));
    for (uint32_t index = 0u; index < programs.row_count; index++) {
        uint64_t run_id = (uint64_t)index + 50u;
        CHECK_EQ_I64(test, start_with_rows(programs.rows, programs.row_count), 0);
        CHECK(test, capture_program(&programs.rows[index], run_id, 0u));
        check_matches(test, &programs.rows[index], run_id);
        evhost_close(&host);
    }
}

static void t_matches_real_procd_for_all_set_programs(ctest_t *test) {
    static const char *const chosen[] = {"docker", "docker-2", "factory-disk-watch", "gh-issue", "git-push",
                                         "git-remote-ref"};
    const char *set_name = NULL;
    CHECK(test, hands_programs_set(1u, &programs, &set_name));
    CHECK_EQ_STR(test, set_name, "all");
    for (uint32_t index = 0u; index < sizeof chosen / sizeof chosen[0]; index++) {
        const procd_program *row = hands_find_program(programs.rows, programs.row_count, chosen[index], strlen(chosen[index]));
        uint64_t run_id = (uint64_t)index + 90u;
        CHECK(test, row != NULL);
        CHECK_EQ_I64(test, start_with_rows(programs.rows, programs.row_count), 0);
        CHECK(test, capture_program(row, run_id, 0u));
        check_matches(test, row, run_id);
        evhost_close(&host);
    }
}

static void t_path_slot_prepends_work_root(ctest_t *test) {
    static const procd_template path_tpl[] = {{.prefix = "--dir=", .slot = PROCD_SLOT_PATH, .source = PROCD_FROM_REQUEST}};
    static const procd_program path_row[] = {
        {.name = "pathprog", .path = "/tools/pathprog", .templates = path_tpl, .template_count = 1u}};
    CHECK_EQ_I64(test, start_with_rows(path_row, 1u), 0);
    CHECK(test, capture_program(&path_row[0], 77u, 1u));
    check_matches(test, &path_row[0], 77u);
    CHECK_EQ_STR(test, filled.argv[1], "--dir=/data/work/sub/dir-1");
    evhost_close(&host);
}

static void check_limit_mismatches(ctest_t *test) {
    filled.mem_default_bytes = 123u;
    CHECK(test, !drv_matches_all(&filled, &rec, "work"));
    filled.mem_default_bytes = 0u;
    filled.cpu_default_ms = 2000u;
    CHECK(test, !drv_matches_all(&filled, &rec, "work"));
    filled.cpu_default_ms = 0u;
    filled.nproc_limit = 9u;
    CHECK(test, !drv_matches_all(&filled, &rec, "work"));
    filled.nproc_limit = 0u;
}

static void t_planted_driver_mismatches_are_caught(ctest_t *test) {
    static const char *const env_list[] = {"LC_ALL=C"};
    static const procd_template path_tpl[] = {{.prefix = "--dir=", .slot = PROCD_SLOT_PATH, .source = PROCD_FROM_REQUEST}};
    static const procd_program row[] = {
        {.name = "pathprog", .path = "/tools/pathprog", .templates = path_tpl, .environment = env_list,
         .template_count = 1u, .env_count = 1u}};
    static char bad_arg[] = "--dir=/data/work//sub/dir-1";
    static char bad_path[] = "/tools/other";
    char *saved_arg;
    CHECK_EQ_I64(test, start_with_rows(row, 1u), 0);
    CHECK(test, capture_program(&row[0], 88u, 1u));
    check_matches(test, &row[0], 88u);
    CHECK(test, drv_matches_all(&filled, &rec, "work"));
    CHECK(test, !drv_matches_all(&filled, &rec, "other"));
    filled.env_count = 0u;
    CHECK(test, !drv_matches_all(&filled, &rec, "work"));
    filled.env_count = 1u;
    saved_arg = filled.argv[1];
    filled.argv[1] = bad_arg;
    CHECK(test, !drv_matches_all(&filled, &rec, "work"));
    filled.argv[1] = saved_arg;
    saved_arg = filled.argv[0];
    filled.argv[0] = bad_path;
    CHECK(test, !drv_matches_all(&filled, &rec, "work"));
    filled.argv[0] = saved_arg;
    check_limit_mismatches(test);
    evhost_close(&host);
}

CTEST_SUITE("hands_driver",
            {"matches_real_procd_for_every_program", t_matches_real_procd_for_every_program},
            {"matches_real_procd_for_all_set_programs", t_matches_real_procd_for_all_set_programs},
            {"path_slot_prepends_work_root", t_path_slot_prepends_work_root},
            {"planted_driver_mismatches_are_caught", t_planted_driver_mismatches_are_caught})
