#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/proc/src/procd_internal.h"

bool procd_sweeping(const procd *driver) {
    uint32_t state = driver->sweep.state;
    return state == PROCD_SWEEP_PENDING || state == PROCD_SWEEP_TERM || state == PROCD_SWEEP_KILL;
}

bool procd_swept(const procd *driver) {
    return driver->sweep.state == PROCD_SWEEP_OFF || driver->sweep.state == PROCD_SWEEP_DONE;
}

void procd_sweep_begin(procd *driver) {
    if (driver->config.instance == NULL) return;
    if (!procd_prefix(driver->config.instance, driver->sweep.prefix, sizeof driver->sweep.prefix)) {
        driver->sweep.state = PROCD_SWEEP_FAILED;
        return;
    }
    driver->sweep.state = PROCD_SWEEP_PENDING;
}

static bool parse_number(const char *text, size_t len, uint64_t most, uint64_t *out) {
    uint64_t value = 0;
    if (len == 0u || len > PROCD_UINT_DIGITS) return false;
    for (size_t index = 0; index < len; index++) {
        uint8_t letter = (unsigned char)text[index];
        if (letter < '0' || letter > '9') return false;
        uint64_t digit = (uint64_t)letter - '0';
        if (value > (most - digit) / PROCD_DECIMAL) return false;
        value = value * PROCD_DECIMAL + digit;
    }
    *out = value;
    return true;
}

static bool parse_value(const pproc_found_t *found, procd_orphan *orphan) {
    uint64_t kind = 0;
    size_t len = found->value_len < PPROC_TAG_VALUE_MAX ? found->value_len : 0u;
    const char *colon = memchr(found->value, ':', len);
    if (colon == NULL) return false;
    size_t head = (size_t)(colon - found->value);
    if (!parse_number(found->value, head, UINT16_MAX, &kind)) return false;
    if (!parse_number(colon + 1, len - head - 1u, UINT64_MAX, &orphan->run_id)) return false;
    return core_narrow_u16(kind, &orphan->kind);
}

static bool known(const procd_sweep *sweep, int64_t group) {
    for (uint32_t index = 0; index < sweep->count; index++) {
        if (sweep->orphans[index].group == group) return true;
    }
    return false;
}

static bool named(const procd_sweep *sweep, uint64_t run_id) {
    for (uint32_t index = 0; index < sweep->count; index++) {
        if (sweep->orphans[index].named != 0u && sweep->orphans[index].run_id == run_id) return true;
    }
    return false;
}

static void signal_group(procd *driver, int64_t group, int32_t signal_number) {
    (void)driver->config.sys->kill(driver->config.sys_ctx, -group, signal_number);
}

static void report(procd *driver, procd_orphan *orphan) {
    proc_unknown record = {.run_id = orphan->run_id, .request_kind = orphan->kind, .reason = PROC_UNKNOWN_LOST_CHILD};
    orphan->named = 1u;
    procd_emit(driver, driver->config.kinds.unknown, &record, PROC_UNKNOWN_BYTES);
}

static void adopt(procd *driver, const pproc_found_t *found) {
    procd_sweep *sweep = &driver->sweep;
    procd_orphan *orphan = &sweep->orphans[sweep->count];
    *orphan = (procd_orphan){.group = found->group};
    sweep->count++;
    driver->counts.orphans++;
    signal_group(driver, found->group, SIGTERM);
    if (parse_value(found, orphan) && !named(sweep, orphan->run_id)) report(driver, orphan);
}

static void adopt_new(procd *driver, int64_t count) {
    procd_sweep *sweep = &driver->sweep;
    for (int64_t index = 0; index < count; index++) {
        const pproc_found_t *found = &sweep->found[index];
        if (found->group <= 1 || known(sweep, found->group)) continue;
        if (sweep->count >= PROCD_ORPHANS_MAX) {
            sweep->state = PROCD_SWEEP_FAILED;
            return;
        }
        adopt(driver, found);
    }
}

static void kill_found(procd *driver, int64_t count) {
    for (int64_t index = 0; index < count; index++) {
        int64_t group = driver->sweep.found[index].group;
        if (group > 1) signal_group(driver, group, SIGKILL);
    }
}

static int64_t scan(procd *driver) {
    procd_sweep *sweep = &driver->sweep;
    int64_t count = driver->config.scan->scan(driver->config.sys_ctx, sweep->prefix, sweep->found, PROCD_ORPHANS_MAX);
    if (count < 0 || count > PROCD_ORPHANS_MAX) sweep->state = PROCD_SWEEP_FAILED;
    return count;
}

static void enter(procd_sweep *sweep, uint32_t state, uint64_t now) {
    sweep->state = state;
    sweep->since_ms = now;
}

void procd_sweep_turn(procd *driver, uint64_t now) {
    procd_sweep *sweep = &driver->sweep;
    if (!procd_sweeping(driver)) return;
    int64_t count = scan(driver);
    if (sweep->state == PROCD_SWEEP_FAILED) return;
    if (count == 0) {
        sweep->state = PROCD_SWEEP_DONE;
        return;
    }
    if (sweep->state == PROCD_SWEEP_PENDING) enter(sweep, PROCD_SWEEP_TERM, now);
    adopt_new(driver, count);
    if (sweep->state == PROCD_SWEEP_TERM && now - sweep->since_ms >= driver->config.kill_grace_ms) {
        enter(sweep, PROCD_SWEEP_KILL, now);
    }
    if (sweep->state != PROCD_SWEEP_KILL) return;
    kill_found(driver, count);
    if (now - sweep->since_ms >= PROCD_SWEEP_WATCH_MS) sweep->state = PROCD_SWEEP_FAILED;
}
