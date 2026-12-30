#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"

static const uint8_t HOOKS_PAGE_PATH[] = "/hooks/page";
static const uint8_t HOOKS_INSTAGRAM_PATH[] = "/hooks/instagram";
static const char HOOKS_NO_PORT[] = "cannot listen for hooks on 127.0.0.1; going on without it";

static const hookserve_config HOOKS_TEMPLATE = {
    .hooks = {.page_path = {HOOKS_PAGE_PATH, sizeof HOOKS_PAGE_PATH - 1u},
              .instagram_path = {HOOKS_INSTAGRAM_PATH, sizeof HOOKS_INSTAGRAM_PATH - 1u}},
    .page_secret_name = {.ptr = "PAGE_SECRET", .len = sizeof "PAGE_SECRET" - 1u},
    .page_token_name = {.ptr = "PAGE_TOKEN", .len = sizeof "PAGE_TOKEN" - 1u},
    .instagram_secret_name = {.ptr = "INSTAGRAM_SECRET", .len = sizeof "INSTAGRAM_SECRET" - 1u},
    .instagram_token_name = {.ptr = "INSTAGRAM_TOKEN", .len = sizeof "INSTAGRAM_TOKEN" - 1u},
};

bool root_wire_hooks(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    if (wiring == NULL || system == NULL || wish == NULL) return false;
    if (wish->system >= EV_MAX_SYSTEMS || root_entry_of(system, wish->kind) != &hooks_received_entry) return false;
    if (wiring->binding_count >= DRVLOOP_BINDINGS) return false;
    wiring->bindings[wiring->binding_count] =
        (drv_binding){.system = wish->system, .kind = wish->kind, .driver = wish->slot};
    wiring->binding_count++;
    return true;
}

bool root_hooks_init(const root_crew *crew) {
    root_memory *memory;
    hookserve_config config;
    if (crew == NULL || crew->memory == NULL || crew->world == NULL) return false;
    memory = crew->memory;
    if (!memory->hooks.bound || memory->args.hooks_port == 0) return true;
    if (crew->world->hooks_listener == NULL) return false;
    config = HOOKS_TEMPLATE;
    config.host = &memory->host;
    config.listener = crew->world->hooks_listener;
    config.mono = crew->world->mono;
    config.wall = crew->world->wall;
    config.secret_store = &memory->store;
    config.blob_store = &memory->stores;
    config.system = memory->hooks.system;
    config.received_kind = memory->hooks.received_kind;
    config.blob_kind = memory->hooks.blob_kind;
    return hookserve_init(&memory->hooks.server, &config);
}

void root_hooks_listen(const root_crew *crew) {
    root_hooks *hooks = &crew->memory->hooks;
    uint16_t port = crew->memory->args.hooks_port;
    core_buf_t line;
    if (hooks->server.config.host == NULL) return;
    if (crew->memory->held.hooks) {
        hooks->listening = true;
        return;
    }
    hooks->listening = hookserve_listen(&hooks->server, &port);
    if (!hooks->listening) {
        (void)root_fail(crew, HOOKS_NO_PORT);
        return;
    }
    if (!core_buf_init(&line, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&line, "serving hooks on http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, "/hooks/page and /hooks/instagram");
    root_line_say(crew, &line, false);
}
