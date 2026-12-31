#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootstore/rootstore.h"
#include "lib/drv/roottimes/roottimes.h"
#include "lib/drv/rootwatch/rootwatch.h"

static const char APPEND_FAILED[] = "appending to the event log failed; stopping so that a restart replays the log";

static uint32_t failed_push(const drv_inlet *inlet) {
    if (inlet->last_rc == EVHOST_OK || inlet->last_rc == EVHOST_FULL) return EVHOST_OK;
    return inlet->last_rc;
}

static uint32_t default_stop_cause(const root_memory *memory) {
    const drv_inlet *inlets[] = {&memory->clock.inlet, &memory->sockets.inlet, &memory->calls.inlet,
                                 &memory->stores.inlet, &memory->media.maker.inlet, &memory->issuer_inlet};
    for (size_t index = 0; index < sizeof inlets / sizeof inlets[0]; index++) {
        uint32_t code = failed_push(inlets[index]);
        if (code != EVHOST_OK) return code;
    }
    return EVHOST_OK;
}

static uint32_t custom_stop_cause(const root_memory *memory) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        const drv_inlet *inlet = NULL;
        uint32_t code;
        if (spec->inlet != NULL) inlet = spec->inlet(memory);
        code = inlet != NULL ? failed_push(inlet) : EVHOST_OK;
        if (code != EVHOST_OK) return code;
    }
    return failed_push(&memory->issuer_inlet);
}

static bool is_built_in(const root_memory *memory) {
    if (memory->driver_count != 0 || memory->keys.table_count != 0) return false;
    return memory->pages.table_count == 0 && memory->pageline.table_count == 0;
}

static uint32_t stop_cause(const root_memory *memory) {
    uint32_t result = memory->loop.host_rc;
    uint32_t code;
    if (result != EVHOST_OK && result != EVHOST_NOT_OPEN) return result;
    code = is_built_in(memory) ? default_stop_cause(memory) : custom_stop_cause(memory);
    if (code == EVHOST_OK) code = failed_push(&memory->keys.gone);
    if (code == EVHOST_OK) code = failed_push(&memory->watch.inlet);
    if (code != EVHOST_OK) return code;
    if (root_settings_stop_cause(memory) != EVHOST_OK) return root_settings_stop_cause(memory);
    return result;
}

static int32_t host_failed(const root_crew *crew) {
    uint32_t result;
    evhost_close(&crew->memory->host);
    result = stop_cause(crew->memory);
    if (result == EVHOST_POISONED) return root_poisoned(crew);
    if (result == EVHOST_IO || result == EVHOST_NO_SPACE) {
        crew->memory->disk_failed = true;
        root_warn(crew, APPEND_FAILED);
        return ROOT_EXIT_HOST;
    }
    root_warn_on(crew, "the host stopped: ", core_str_from_cstr(root_host_rc_name(result)));
    return ROOT_EXIT_HOST;
}

static void say_space(const root_crew *crew, bool low) {
    evhost_space space;
    core_buf_t line;
    root_line_open(crew, &line);
    if (!low) {
        root_line_put(&line, "disk space recovered");
        root_line_say(crew, &line, true);
        return;
    }
    root_line_put(&line, "low disk space");
    if (evhost_space_read(&crew->memory->host, &space)) {
        root_line_put(&line, ": ");
        core_buf_put_u64(&line, space.free_bytes);
        root_line_put(&line, " bytes free, ");
        core_buf_put_u64(&line, space.push_mark);
        root_line_put(&line, " needed to take new requests");
    }
    root_line_put(&line, "; waiting");
    root_line_say(crew, &line, true);
}

static void space_note(const root_crew *crew, drvloop_rc result) {
    root_memory *memory = crew->memory;
    uint64_t now = crew->world->mono.ops->now_ms(crew->world->mono.ctx);
    if (result != DRVLOOP_LOW_SPACE) {
        if (memory->low_space) say_space(crew, false);
        memory->low_space = false;
        return;
    }
    if (!memory->low_space || now < memory->low_said_ms || now - memory->low_said_ms >= ROOT_LOW_SPACE_EVERY_MS) {
        say_space(crew, true);
        memory->low_said_ms = now;
    }
    memory->low_space = true;
}

int32_t root_turn_one(const root_crew *crew) {
    drvloop_rc result;
    if (crew->world->stopping(crew->world->context)) return ROOT_EXIT_OK;
    if (drv_inlet_retry(&crew->memory->issuer_inlet) == DRV_STOPPED) return host_failed(crew);
    if (!root_settings_retry(crew->memory) || !root_keys_retry(crew->memory)) return host_failed(crew);
    crew->memory->counter.spent = (root_spent){{0}};
    root_times_turn_begin(crew->memory);
    result = drvloop_turn(&crew->memory->loop);
    if (result != DRVLOOP_OK && result != DRVLOOP_LOW_SPACE) return host_failed(crew);
    space_note(crew, result);
    root_media_note(crew);
    if (crew->memory->times.running) root_times_turn_end(crew, root_part_name(crew->memory, root_times_ran(crew->memory)));
    if (!root_watch_turn(crew)) return host_failed(crew);
    root_ready_check(crew);
    return ROOT_GOING;
}

static int32_t not_bound(const root_crew *crew, plis_rc_t result) {
    crew->memory->outside_failed = true;
    if (result == PLIS_INUSE) return root_fail(crew, "cannot listen on 127.0.0.1: the port is in use");
    return root_fail(crew, "cannot listen on 127.0.0.1: the bind failed");
}

static int32_t listen_now(const root_crew *crew) {
    root_memory *memory = crew->memory;
    uint16_t port = memory->args.port;
    plis_rc_t result = plis_listen(crew->world->listener, &port);
    core_buf_t line;
    if (result != PLIS_OK) return not_bound(crew, result);
    memory->listening = true;
    if (!core_buf_init(&line, memory->line, sizeof memory->line)) return ROOT_EXIT_FAILED;
    root_line_put(&line, "serving http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, memory->path);
    root_line_put(&line, ", events replayed ");
    core_buf_put_u64(&line, memory->report.records);
    root_line_put(&line, ", torn bytes cut ");
    core_buf_put_u64(&line, memory->report.torn_bytes);
    root_line_say(crew, &line, false);
    return ROOT_GOING;
}

int32_t root_listen_all(const root_crew *crew) {
    int32_t code = listen_now(crew);
    if (code == ROOT_GOING) root_media_listen(crew);
    if (code == ROOT_GOING) root_hooks_listen(crew);
    if (code == ROOT_GOING) root_line_listen(crew);
    if (code == ROOT_GOING) root_ready_begin(crew);
    if (code == ROOT_GOING) root_times_serving(crew);
    return code;
}

void root_wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) cursor[index] = 0;
}

void root_wipe_drivers(root_memory *memory) {
    root_wipe(&memory->sockets, sizeof memory->sockets);
    root_wipe(&memory->calls, sizeof memory->calls);
    root_wipe(&memory->media.server, sizeof memory->media.server);
    root_wipe(&memory->hooks.server, sizeof memory->hooks.server);
    root_wipe(&memory->keys.server, sizeof memory->keys.server);
    root_wipe(&memory->pages.server, sizeof memory->pages.server);
    root_wipe(&memory->pageline.server, sizeof memory->pageline.server);
}

static void say_dropped(const root_crew *crew) {
    core_buf_t line;
    if (crew->memory->dropped == 0) return;
    root_line_open(crew, &line);
    root_line_put(&line, "dropped ");
    core_buf_put_u64(&line, crew->memory->dropped);
    root_line_say(crew, &line, false);
}

static void ports_close(const root_crew *crew) {
    root_memory *memory = crew->memory;
    if (memory->listening) plis_drop(crew->world->listener);
    if (memory->media.listening) plis_drop(crew->world->media_listener);
    if (memory->hooks.listening) plis_drop(crew->world->hooks_listener);
    root_keys_end(crew);
    root_pages_end(crew);
    root_line_end(crew);
    memory->listening = false;
    memory->media.listening = false;
    memory->hooks.listening = false;
}

void root_forget(const root_crew *crew) {
    root_memory *memory = crew->memory;
    say_dropped(crew);
    root_store_end(crew);
    secrets_forget(&memory->store);
    root_wipe(&memory->access, sizeof memory->access);
    root_wipe(memory->why, sizeof memory->why);
    evhost_close(&memory->host);
}

int32_t root_exit(const root_crew *crew, int32_t code) {
    root_memory *memory = crew->memory;
    const root_world *world = crew->world;
    root_forget(crew);
    ports_close(crew);
    root_times_stopping(crew);
    root_times_end(crew);
    if (memory->locked) (void)world->lock.ops->release(world->lock.ctx);
    memory->locked = false;
    return code;
}
