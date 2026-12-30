#include "lib/drv/rootwatch/rootwatch.h"

#include <string.h>

int32_t root_watch_fits(const root_crew *crew, const root_watch_plan *plan) {
    if (plan == NULL || plan->room_bytes <= ROOT_WATCH_ROOM_BYTES) return ROOT_GOING;
    return root_fail_on(crew, "the watch needs more room than this program has for it: ", core_str_from_cstr(plan->selector));
}

static const void *watched_state(root_memory *memory) {
    const root_watch *watch = &memory->watch;
    return root_state_named(memory, watch->plan->selector, watch->plan->state_bytes);
}

static void say_nobody_watches(const root_crew *crew) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "no alarms: the application has no plan for the watch");
    root_line_say(crew, &line, false);
}

int32_t root_watch_stands(const root_crew *crew) {
    const root_watch_plan *plan = crew->memory->watch.plan;
    if (plan == NULL) {
        say_nobody_watches(crew);
        return ROOT_GOING;
    }
    if (watched_state(crew->memory) != NULL) return ROOT_GOING;
    return root_fail_on(crew, "the front system has no state of this name and size for the watch: ", core_str_from_cstr(plan->selector));
}

void root_watch_begin(const root_crew *crew, const root_watch_plan *plan) {
    root_watch *watch = &crew->memory->watch;
    memset(watch, 0, sizeof *watch);
    watch->plan = plan;
    watch->inlet = (drv_inlet){.host = &crew->memory->host, .bytes = watch->held, .capacity = sizeof watch->held};
}

static void say_unread(const root_crew *crew) {
    const reqtime *times = &crew->memory->times.times;
    root_watch *watch = &crew->memory->watch;
    const bool unread = reqtime_days_unread(times) != 0;
    core_buf_t line;
    if (unread == watch->unread) return;
    watch->unread = unread;
    if (!unread) return;
    root_line_open(crew, &line);
    root_line_put(&line, "the request times of a day cannot be read, until then only full tables raise an alarm: ");
    if (reqtime_unread_name(times, &line)) root_line_say(crew, &line, true);
}

static bool look_due(root_watch *watch, bool known, uint64_t now_ms) {
    const bool waits = watch->again || (watch->blind && known);
    if (!waits && now_ms >= watch->looked_ms && now_ms - watch->looked_ms < ROOT_WATCH_EVERY_MS) return false;
    watch->again = false;
    watch->blind = !known;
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
    root_watch_look look = {.room = watch->room, .sums = &memory->times.times.follow.sums, .program = program,
                            .payload = watch->payload, .capacity = sizeof watch->payload, .sums_known = reqtime_sums_known(&memory->times.times)};
    if (!look_ready(crew)) return true;
    say_unread(crew);
    if (drv_inlet_holding(&watch->inlet)) return drv_inlet_retry(&watch->inlet) != DRV_STOPPED;
    look.now_us = posix_clock_utc_us(crew->world->times.clock);
    watch->plan->piece(watch->room, &memory->host, look.now_us);
    if (!look_due(watch, look.sums_known, crew->world->mono.ops->now_ms(crew->world->mono.ctx))) return true;
    look.state = watched_state(memory);
    return look.state == NULL || !watch->plan->next(&look) || tell(memory, &look);
}
