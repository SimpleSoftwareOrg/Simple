#include <stddef.h>

#include "lib/drv/rootpages/src/rootpages_internal.h"

static const void *ports_state(void *context, uint16_t system, const char *name, uint32_t *bytes) {
    const root_memory *memory = context;
    uint16_t selector = evhost_selector(&memory->host, system, name);
    *bytes = 0;
    return selector == EVHOST_NONE ? NULL : evhost_state(&memory->host, system, selector, bytes);
}

static const ev_system *ports_system(void *context, uint16_t system) {
    const root_memory *memory = context;
    const ev_application *running = memory->host.config.application;
    return running == NULL || system >= running->system_count ? NULL : running->systems[system];
}

static uint64_t ports_events(void *context, uint16_t system) {
    const root_memory *memory = context;
    return evhost_next_seq(&memory->host, system);
}

static uint64_t ports_skipped(void *context) {
    const root_memory *memory = context;
    return memory->report.skipped;
}

static bool ports_push(void *context, const evhost_input *input) {
    root_memory *memory = context;
    return evhost_push(&memory->host, input) == EVHOST_OK;
}

static bool ports_store_serves(void *context, core_str_t name) {
    const root_memory *memory = context;
    return keystore_serves(&memory->vault.store, name);
}

static core_str_t ports_audience(void *context) {
    const root_memory *memory = context;
    return memory->pages.server.config.signin.site.token.audience;
}

static root_page_times ports_times(void *context) {
    const root_memory *memory = context;
    const root_times *times = &memory->times;
    const core_str_t version = {times->version, times->versioned ? sizeof times->version : 0};
    const bool known = times->running && reqtime_sums_known(&times->times);
    const void *room = memory->watch.plan == NULL ? NULL : memory->watch.room;
    return (root_page_times){.sums = &times->times.follow.sums, .watch_room = room, .version = version, .known = known,
                             .days_unread = times->running ? reqtime_days_unread(&times->times) : 0};
}

static root_page_log ports_log(void *context) {
    root_memory *memory = context;
    const evhost *host = &memory->host;
    const ports_kfs_t *files = &host->config.files;
    if (!evhost_is_open(host)) return (root_page_log){0};
    memory->pages.log_reads = (ports_kfs_ops_t){.read_all = files->ops->read_all, .read_at = files->ops->read_at};
    return (root_page_log){.plan = &host->plan, .versions = host->versions, .files = {.ops = &memory->pages.log_reads, .ctx = files->ctx},
                           .name = host->config.file_name, .starts = evhost_starts(host), .end = evhost_synced_end(host)};
}

static bool ports_has_line(void *context) {
    const root_memory *memory = context;
    return memory->pageline.listening;
}

root_page_ports root_pages_ports(root_memory *memory, const root_world *world) {
    return (root_page_ports){.context = memory, .state = ports_state, .system = ports_system, .events = ports_events,
                             .skipped = ports_skipped, .push = ports_push, .store_serves = ports_store_serves,
                             .audience = ports_audience, .times = ports_times, .log = ports_log,
                             .has_line = ports_has_line, .mono = world->mono, .wall = world->wall, .random = world->random};
}
