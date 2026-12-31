#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/src/procd_internal.h"

enum { ROOT_LEAST = 2 };

static bool kinds_ok(const procd_kinds *kinds) {
    uint16_t list[PROCD_KIND_COUNT] = {kinds->start_wanted, kinds->kill_wanted, kinds->started, kinds->exited,
                                       kinds->killed, kinds->timed_out, kinds->unknown, kinds->start_refused,
                                       kinds->output_stored, kinds->blob_stored};
    if (kinds->system >= EV_MAX_SYSTEMS) return false;
    for (uint32_t index = 0; index < PROCD_KIND_COUNT; index++) {
        if (list[index] < EV_SCOPE_KINDS) return false;
        for (uint32_t prev = 0; prev < index; prev++) {
            if (list[prev] == list[index]) return false;
        }
    }
    return true;
}

static bool ports_ok(const procd_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL || config->sys == NULL) return false;
    if (config->store == NULL) return false;
    return config->dirs.ops != NULL && config->dirs.ops->open_dir != NULL && config->dirs.ops->close_dir != NULL;
}

static bool root_ok(const char *root) {
    size_t len = root == NULL ? 0u : strlen(root);
    if (len < ROOT_LEAST || len > PROCD_ROOT_MAX || root[0] != '/') return false;
    return procd_path_ok(root + 1, len - 1u);
}

static bool graces_ok(const procd_config *config) {
    if (config->kill_grace_ms > PROC_GRACE_MAX_MS || config->drain_grace_ms > PROC_GRACE_MAX_MS) return false;
    if (config->run_limit > PROCD_RUNS_MAX || config->flush_ms > PROCD_FLUSH_MAX_MS) return false;
    return config->poll_ms <= PROCD_POLL_MAX_MS;
}

static bool key_byte_ok(uint8_t value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9');
}

static bool instance_ok(const procd_config *config) {
    size_t len = 0;
    if (config->instance == NULL) return true;
    while (len <= PROCD_INSTANCE_MAX && config->instance[len] != '\0') len++;
    if (len == 0u || len > PROCD_INSTANCE_MAX || config->scan == NULL || config->scan->scan == NULL) return false;
    for (size_t index = 0; index < len; index++) {
        if (!key_byte_ok((unsigned char)config->instance[index])) return false;
    }
    return true;
}

static bool config_ok(const procd_config *config) {
    if (config == NULL || config->host == NULL || !ports_ok(config) || !kinds_ok(&config->kinds)) return false;
    return graces_ok(config) && root_ok(config->work_root) && procd_rows_ok(config) && instance_ok(config);
}

static uint32_t or_default(uint32_t value, uint32_t fallback) {
    return value == 0u ? fallback : value;
}

static bool runs_init(procd *driver) {
    for (uint32_t index = 0; index < PROCD_RUNS_MAX; index++) {
        if (!pproc_init(&driver->runs[index].proc, driver->config.sys, driver->config.sys_ctx)) return false;
        driver->runs[index].cwd_fd = -1;
    }
    return true;
}

bool procd_init(procd *driver, const procd_config *config) {
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (!config_ok(config)) return false;
    driver->config = *config;
    driver->config.kill_grace_ms = or_default(config->kill_grace_ms, PROCD_KILL_GRACE_MS);
    driver->config.drain_grace_ms = or_default(config->drain_grace_ms, PROCD_DRAIN_GRACE_MS);
    driver->config.poll_ms = or_default(config->poll_ms, PROCD_POLL_MS);
    driver->config.run_limit = or_default(config->run_limit, PROCD_RUN_LIMIT);
    driver->config.flush_ms = or_default(config->flush_ms, PROCD_FLUSH_MS);
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held, .capacity = PROCD_ANSWER_BYTES};
    procd_sweep_begin(driver);
    if (!runs_init(driver)) {
        memset(driver, 0, sizeof *driver);
        return false;
    }
    driver->ready = true;
    return true;
}

static const drv_ops procd_ops = {.take = procd_take, .idle_ms = procd_idle_ms,
                                  .turn = procd_turn, .busy = procd_busy};
static const drv_ops procd_watch_ops = {.take = procd_take, .idle_ms = procd_idle_ms,
                                        .turn = procd_turn, .busy = procd_busy, .report = procd_report};

drv procd_driver(procd *driver) {
    bool watching = driver != NULL && driver->config.watches;
    return (drv){.self = driver, .ops = watching ? &procd_watch_ops : &procd_ops, .inlet = NULL,
                 .watch_max = watching ? PROCD_WATCHES : 0u};
}

uint64_t procd_now(const procd *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

bool procd_busy(const void *self) {
    (void)self;
    return false;
}

uint32_t procd_active(const procd *driver) {
    uint32_t count = 0;
    if (driver == NULL || !driver->ready) return 0;
    for (uint32_t index = 0; index < PROCD_RUNS_MAX; index++) {
        count += driver->runs[index].state != PROCD_FREE ? 1u : 0u;
    }
    return count;
}

uint32_t procd_idle_ms(const void *self) {
    const procd *driver = self;
    if (driver == NULL || !driver->ready) return UINT32_MAX;
    bool quiet = procd_active(driver) == 0u && driver->answer_count == 0u && !drv_inlet_holding(&driver->inlet);
    return quiet && !procd_sweeping(driver) ? UINT32_MAX : driver->config.poll_ms;
}

procd_counts procd_get_counts(const procd *driver) {
    procd_counts empty = {0};
    return driver != NULL && driver->ready ? driver->counts : empty;
}

static int32_t run_index(const procd *driver, uint64_t run_id) {
    for (int32_t index = 0; index < PROCD_RUNS_MAX; index++) {
        if (driver->runs[index].state != PROCD_FREE && driver->runs[index].run_id == run_id) return index;
    }
    return -1;
}

const procd_run *procd_run_of(const procd *driver, uint64_t run_id) {
    int32_t index = driver == NULL ? -1 : run_index(driver, run_id);
    return index < 0 ? NULL : &driver->runs[index];
}

procd_run *procd_run_find(procd *driver, uint64_t run_id) {
    int32_t index = run_index(driver, run_id);
    return index < 0 ? NULL : &driver->runs[index];
}

procd_run *procd_free_run(procd *driver) {
    if (procd_active(driver) >= driver->config.run_limit) return NULL;
    for (uint32_t index = 0; index < PROCD_RUNS_MAX; index++) {
        if (driver->runs[index].state == PROCD_FREE) return &driver->runs[index];
    }
    return NULL;
}
