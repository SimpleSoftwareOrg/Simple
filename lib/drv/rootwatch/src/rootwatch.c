#include "lib/drv/rootwatch/rootwatch.h"

void root_watch_begin(const root_crew *crew, const root_watch_plan *plan) {
    root_watch *watch = &crew->memory->watch;
    *watch = (root_watch){.plan = plan};
    watch->inlet = (drv_inlet){.host = &crew->memory->host, .bytes = watch->held, .capacity = sizeof watch->held};
}

static bool look_due(root_watch *watch, uint64_t now_ms) {
    if (!watch->again && now_ms >= watch->looked_ms && now_ms - watch->looked_ms < ROOT_WATCH_EVERY_MS) return false;
    watch->again = false;
    watch->looked_ms = now_ms;
    return true;
}

static bool look_ready(const root_crew *crew) {
    const root_memory *memory = crew->memory;
    bool named = memory->times.versioned || crew->world->times.read_on == NULL;
    return memory->watch.plan != NULL && memory->times.running && memory->times.serving && named && !memory->low_space;
}

static bool tell(root_memory *memory, const root_watch_look *look) {
    const evhost_input input = {.system = memory->access.front, .kind = look->kind, .payload = memory->watch.payload, .len = look->length};
    if (look->length > sizeof memory->watch.payload) return true;
    memory->watch.again = true;
    return drv_inlet_push(&memory->watch.inlet, &input) != DRV_STOPPED;
}

bool root_watch_turn(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_watch *watch = &memory->watch;
    const core_str_t program = {memory->times.version, memory->times.versioned ? sizeof memory->times.version : 0};
    root_watch_look look = {.sums = &memory->times.times.follow.sums, .program = program, .payload = watch->payload, .capacity = sizeof watch->payload};
    if (!look_ready(crew)) return true;
    if (drv_inlet_holding(&watch->inlet)) return drv_inlet_retry(&watch->inlet) != DRV_STOPPED;
    look.now_us = posix_clock_utc_us(crew->world->times.clock);
    watch->plan->piece(&memory->host, look.now_us);
    if (!look_due(watch, crew->world->mono.ops->now_ms(crew->world->mono.ctx))) return true;
    look.sums_known = reqtime_caught_up(&memory->times.times);
    look.state = root_state_named(memory, watch->plan->selector, watch->plan->state_bytes);
    return look.state == NULL || !watch->plan->next(&look) || tell(memory, &look);
}
