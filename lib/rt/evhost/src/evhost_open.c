#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static evhost_rc open_checks(const evhost *host, const evhost_config *config) {
    evhost_rc result;
    if (host == NULL || config == NULL) return EVHOST_ARG;
    if (host->open || host->starting || host->delivering) return EVHOST_ARG;
    result = evhost_config_check(config);
    if (result != EVHOST_OK || config->resume == NULL) return result;
    return evhost_resume_fits(config) ? EVHOST_OK : EVHOST_PLACE;
}

static void open_reset(evhost *host, const evhost_config *config) {
    evhost_blob_fn blobs = host->blobs;
    void *blob_context = host->blob_context;
    memset(host, 0, sizeof *host);
    host->config = *config;
    host->blobs = blobs;
    host->blob_context = blob_context;
    host->last_system = EVHOST_NONE;
}

static evhost_rc open_lock(evhost *host) {
    const ports_lock_t *lock = &host->config.lock;
    if (lock->ops->acquire(lock->ctx, host->config.lock_key, EVHOST_LOCK_DEADLINE) != PORTS_LOCK_OK) {
        return EVHOST_LOCKED;
    }
    host->starting = true;
    return EVHOST_OK;
}

static evhost_rc open_plan(evhost *host, evhost_report *report) {
    evplan_args args = {.application = host->config.application, .mode = EVWIRE_STRICT,
                        .tables = host->config.tables};
    bool folded = host->config.resume != NULL;
    evplan_rc built = folded ? evplan_build_beside(&host->plan, &args, &report->wiring) : evplan_build(&host->plan, &args, &report->wiring);
    if (built == EVPLAN_MEMORY) return EVHOST_MEMORY;
    if (built == EVPLAN_ARG) return EVHOST_ARG;
    if (built != EVPLAN_OK) return EVHOST_WIRING;
    if (!evhost_waits_hold(host)) return EVHOST_ARG;
    evhost_marks(host);
    if (!evhost_layout(host)) return EVHOST_MEMORY;
    return folded ? evhost_resume_take(host, report) : EVHOST_OK;
}

evhost_rc evhost_limits(evhost *host) {
    uint32_t group_max = rawfile_group_max(&host->file);
    uint16_t count = evplan_system_count(&host->plan);
    if (group_max > host->config.group_bytes) return EVHOST_GROUP;
    host->group_limit = group_max;
    for (uint16_t system = 0; system < count; system++) {
        if (evplan_step_bytes(&host->plan, system) > group_max) return EVHOST_GROUP;
    }
    return EVHOST_OK;
}

static evhost_rc open_links(evhost *host, evhost_report *report) {
    evlink_rc result = evlink_begin(&host->links);
    report->links = result;
    return evhost_link_failure(result);
}

static evhost_rc open_sequence(evhost *host, evhost_report *report) {
    evhost_rc result = open_plan(host, report);
    if (result == EVHOST_OK) result = evhost_recover(host, report);
    if (result == EVHOST_OK) result = evhost_limits(host);
    if (result == EVHOST_OK) result = open_links(host, report);
    if (result == EVHOST_OK) result = evhost_open_space(host, report);
    if (result == EVHOST_OK) result = evhost_write_open_group(host, report);
    if (result == EVHOST_OK) result = evhost_redeliver(host, &report->redelivered);
    if (result == EVHOST_OK) result = evhost_start_group(host);
    if (result != EVHOST_OK) return evhost_fail(host, result);
    host->starting = false;
    host->last_system = EVHOST_NONE;
    return EVHOST_OK;
}

static void end_resume(evhost *host, const evhost_config *config) {
    if (config != NULL && config->resume != NULL) evhost_beside_close(config->resume);
    if (host != NULL) host->config.resume = NULL;
}

evhost_rc evhost_open(evhost *host, const evhost_config *config, evhost_report *report) {
    evhost_report local;
    evhost_rc result;
    if (host != NULL && host->stopping) evhost_close(host);
    result = open_checks(host, config);
    memset(&local, 0, sizeof local);
    local.system = EVHOST_NONE;
    if (result == EVHOST_OK) {
        open_reset(host, config);
        result = open_lock(host);
    }
    if (result == EVHOST_OK) result = open_sequence(host, &local);
    end_resume(host, config);
    local.result = result;
    if (report != NULL) *report = local;
    return result;
}
