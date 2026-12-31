#include "apps/demo/host/tests/served_run.h"

#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/file/demo_settings.h"
#include "apps/demo/root/demo_root.h"
#include "apps/demo/root/tests/kit.h"

static const char INITIALIZE[] =
    "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\","
    "\"capabilities\":{},\"clientInfo\":{\"name\":\"sample\",\"version\":\"1.0\"}}}";

static bool add_wires(served_run *run, const void *bytes, size_t length) {
    if (length > sizeof run->wires - run->wire_bytes) return false;
    memcpy(run->wires + run->wire_bytes, bytes, length);
    run->wire_bytes += length;
    return true;
}

static bool take_wiring(served_run *run) {
    const root_wiring *wiring = &kit_sim.memory.wiring;
    return add_wires(run, wiring->clocks, sizeof wiring->clocks) && add_wires(run, wiring->stores, sizeof wiring->stores) &&
           add_wires(run, &wiring->sockets, sizeof wiring->sockets) && add_wires(run, &wiring->media, sizeof wiring->media) &&
           add_wires(run, &wiring->exports, sizeof wiring->exports) &&
           add_wires(run, &wiring->binding_count, sizeof wiring->binding_count) &&
           add_wires(run, &wiring->tick_count, sizeof wiring->tick_count) &&
           add_wires(run, &wiring->call_count, sizeof wiring->call_count);
}

static bool take_file(served_run *run, ports_kfs_t files, const ports_kfs_dirent_t *row) {
    core_str_t name = {row->name, row->name_len};
    size_t taken = 0;
    if (files.ops->read_all(files.ctx, name, (ports_room_t){run->events + run->event_bytes, sizeof run->events - run->event_bytes}, &taken) != PORTS_KFS_OK) {
        return false;
    }
    run->event_bytes += taken;
    return true;
}

static bool take_events(served_run *run) {
    ports_kfs_t files = hostsim_files(&kit_sim, HOSTSIM_PLACE_DATA);
    static ports_kfs_dirent_t rows[HOSTSIM_DATA_FILES];
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){NULL, 0}, (ports_kfs_page_t){rows, HOSTSIM_DATA_FILES, &count, &more}) != PORTS_KFS_OK || more) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!take_file(run, files, &rows[index])) return false;
    }
    return run->event_bytes > 0;
}

static bool take_hello(served_run *run, uint32_t client) {
    core_str_t body = hostsim_body_of(&kit_sim, client);
    if (body.len == 0 || body.len >= sizeof run->hello) return false;
    memcpy(run->hello, body.ptr, body.len);
    return true;
}

static const char *last_line(void) {
    const hostsim_line *line = hostsim_line_at(&kit_sim, hostsim_line_count(&kit_sim) - 1u);
    return line == NULL ? "it does not start" : line->text;
}

const root_config *served_run_linked(void) {
    static root_config config;
    static evhost_config hosting;
    hosting = demo_served_host;
    hosting.wait_kinds = demo_served_waits;
    hosting.wait_kind_count = DEMO_SERVED_WAITS;
    config = demo_root_config;
    config.host = &hosting;
    config.settings = demo_first_settings;
    config.setting_count = DEMO_SETTINGS;
    config.request_times = true;
    return &config;
}

const char *served_run_take(served_run *run, const root_config *config) {
    uint32_t added;
    uint32_t hello;
    memset(run, 0, sizeof *run);
    if (!kit_serving(config)) return last_line();
    added = kit_tool(hostsim_now(&kit_sim), "add", "\"counter\":3,\"amount\":5");
    hello = kit_call(hostsim_now(&kit_sim), INITIALIZE);
    if (!kit_quiet() || !take_hello(run, hello)) return "it gives no greeting";
    run->counted = kit_answer_has(added, "Counter 3 is now 5") && kit_total(3) == 5;
    if (!take_wiring(run)) return "the wiring is too large";
    if (!kit_stopped() || !kit_replays_same()) return "it does not replay to the same states";
    return take_events(run) ? "served" : "the event file cannot be read";
}

const char *served_run_seat(rootapp *into, const rootapp_export *exported, const evseat_room *room) {
    const rootapp_host host = {.room = room, .local_allowed = true};
    rootapp_state state = rootapp_begin(into, exported, &host);
    while (state == ROOTAPP_GOING) state = rootapp_turn(into);
    return state == ROOTAPP_READY ? "ready" : into->sentence;
}
