#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/mod/endpoints/catalog/endpoints_complete.h"

enum { READY_MS_PER_S = 1000 };

typedef struct ready_tables {
    const endpoints_state *held;
    const declare_table *wanted;
} ready_tables;

static ready_tables tables_of(root_memory *memory) {
    ready_tables tables;
    tables.held = root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
    tables.wanted = root_state_named(memory, "declare.table", sizeof(declare_table));
    return tables;
}

static void say_ready(const root_crew *crew) {
    core_buf_t line;
    if (!core_buf_init(&line, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&line, "ready");
    root_line_say(crew, &line, false);
}

void root_ready_say_late(const root_crew *crew, uint64_t after_ms) {
    const ready_tables tables = tables_of(crew->memory);
    const endpoints_gap gap = endpoints_missing(tables.held, tables.wanted);
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "not ready after ");
    core_buf_put_u64(&line, after_ms / READY_MS_PER_S);
    root_line_put(&line, " s: ");
    core_buf_put_u64(&line, gap.held);
    root_line_put(&line, " of ");
    core_buf_put_u64(&line, gap.wanted);
    root_line_put(&line, " rows accepted, first one not: ");
    root_line_put(&line, gap.first == NULL ? "none" : gap.first);
    root_line_say(crew, &line, true);
}

uint32_t root_rows_missing(root_memory *memory) {
    const ready_tables tables = tables_of(memory);
    endpoints_gap gap;
    if (tables.held == NULL || tables.wanted == NULL) return 0;
    gap = endpoints_missing(tables.held, tables.wanted);
    return gap.wanted - gap.held;
}

void root_ready_check(const root_crew *crew) {
    root_memory *memory = crew->memory;
    ready_tables tables;
    uint64_t now;
    if (!memory->listening || memory->ready_said || evhost_searching(&memory->host)) return;
    now = crew->world->mono.ops->now_ms(crew->world->mono.ctx);
    if (memory->ready_late && now < memory->ready_look_ms) return;
    tables = tables_of(memory);
    if (tables.wanted == NULL || endpoints_complete(tables.held, tables.wanted)) {
        say_ready(crew);
        memory->ready_said = true;
        return;
    }
    if (now < memory->ready_look_ms) return;
    if (!memory->ready_late) root_ready_say_late(crew, ROOT_READY_WITHIN_MS);
    memory->ready_late = true;
    memory->ready_look_ms = now + ROOT_READY_AGAIN_MS;
}

void root_ready_begin(const root_crew *crew) {
    crew->memory->ready_look_ms = crew->world->mono.ops->now_ms(crew->world->mono.ctx) + ROOT_READY_WITHIN_MS;
    root_ready_check(crew);
}
