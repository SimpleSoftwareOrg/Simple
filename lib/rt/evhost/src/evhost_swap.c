#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static bool same_name(const ev_system *left, const ev_system *right) {
    if (left == right) return true;
    return right != NULL && right->name != NULL && strcmp(left->name, right->name) == 0;
}

static bool one_differs(const ev_application *old, const ev_application *fresh, uint16_t *changed) {
    uint16_t found = 0;
    if (old->system_count != fresh->system_count) return false;
    for (uint16_t system = 0; system < old->system_count; system++) {
        if (!same_name(old->systems[system], fresh->systems[system])) return false;
        if (old->systems[system] == fresh->systems[system]) continue;
        *changed = system;
        found++;
    }
    return found == 1;
}

static bool same_digest(const evhost_code *left, const evhost_code *right) {
    return memcmp(left->digest, right->digest, sizeof left->digest) == 0;
}

static bool same_code(const evhost_code *left, const evhost_code *right) {
    return left->form == right->form && same_digest(left, right);
}

static bool codes_fit(const evhost_config *config, const evhost_code *codes, uint16_t changed) {
    if (config->codes == NULL || codes == NULL) return config->codes == codes;
    for (uint16_t system = 0; system < config->code_count; system++) {
        if (system == changed && same_digest(&config->codes[system], &codes[system])) return false;
        if (system != changed && !same_code(&config->codes[system], &codes[system])) return false;
    }
    return true;
}

static evhost_rc config_holds(const evhost *host, const evhost_swap_args *args) {
    evhost_config config = host->config;
    config.application = args->application;
    config.tables = args->tables;
    config.codes = args->codes;
    if (args->codes == NULL) config.code_count = 0;
    return evhost_config_check(&config);
}

static evhost_rc same_shape(const evhost *host, const ev_application *fresh, uint16_t system) {
    const ev_application *old = host->config.application;
    if (!evhost_same_catalogs(old->systems[system], fresh->systems[system])) return EVHOST_CATALOG;
    if (!evhost_same_edges(old->systems[system], fresh->systems[system])) return EVHOST_LINKS;
    return evhost_same_routes(old, fresh) ? EVHOST_OK : EVHOST_LINKS;
}

static evhost_rc swap_wanted(const evhost *host, const evhost_swap_args *args, uint16_t *system) {
    evhost_rc result;
    if (args == NULL || args->application == NULL || evplan_tables_meet(&host->config.tables, &args->tables)) return EVHOST_ARG;
    result = config_holds(host, args);
    if (result != EVHOST_OK) return result;
    if (!one_differs(host->config.application, args->application, system)) return EVHOST_SYSTEMS;
    if (!codes_fit(&host->config, args->codes, *system)) return EVHOST_ARG;
    return same_shape(host, args->application, *system);
}

static evhost_rc swap_plan(evhost *host, const evhost_swap_args *args, evhost_swapped *report) {
    evplan_args wanted = {.application = args->application, .mode = EVWIRE_STRICT, .tables = args->tables};
    evplan_rc built = evplan_build_beside(&host->fresh, &wanted, &report->wiring);
    if (built != EVPLAN_OK) return built == EVPLAN_MEMORY ? EVHOST_MEMORY : EVHOST_WIRING;
    if (evplan_step_bytes(&host->fresh, report->system) > host->group_limit) return EVHOST_GROUP;
    return evplan_can_carry(&host->plan, &host->fresh, report->system, &report->misfit) ? EVHOST_OK : EVHOST_STATES;
}

static void take_over(evhost *host, const evhost_swap_args *args, uint16_t system) {
    evhost_config *config = &host->config;
    evplan_carry(&host->plan, &host->fresh, system);
    host->plan = host->fresh;
    config->application = args->application;
    config->tables = args->tables;
    config->codes = args->codes;
    if (config->head_rows != NULL) memset(config->head_rows, 0, config->head_cap * sizeof *config->head_rows);
    evhost_marks(host);
}

static evhost_rc tell_version(evhost *host, uint16_t system) {
    evhost_group group;
    evhost_rc result;
    evhost_group_start(&group, host);
    result = evhost_version_step(&group, system);
    if (result != EVHOST_OK) return evhost_fail(host, result);
    return evhost_group_finish(&group);
}

static evhost_rc swap_ready(evhost *host) {
    if (host == NULL) return EVHOST_ARG;
    if (!host->open) return EVHOST_NOT_OPEN;
    if (host->sealed) return evhost_refuse_late(host);
    return host->delivering || host->starting ? EVHOST_ARG : EVHOST_OK;
}

static evhost_rc swap_space(evhost *host) {
    evhost_rc result = evhost_read_space(host);
    if (result != EVHOST_OK) return result;
    return host->free_bytes < host->step_mark ? EVHOST_LOW_SPACE : EVHOST_OK;
}

evhost_rc evhost_swap(evhost *host, const evhost_swap_args *args, evhost_swapped *report) {
    evhost_swapped local = {.system = EVHOST_NONE, .misfit = {EVPLAN_NONE, EVPLAN_NONE}};
    evhost_rc result = swap_ready(host);
    if (result == EVHOST_OK) result = swap_wanted(host, args, &local.system);
    if (result == EVHOST_OK) result = swap_space(host);
    if (result == EVHOST_OK) result = swap_plan(host, args, &local);
    if (result == EVHOST_OK) take_over(host, args, local.system);
    if (result == EVHOST_OK) result = tell_version(host, local.system);
    if (report != NULL) *report = local;
    return result;
}
