#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_shape.h"
#include "lib/base/core/buf.h"

void club_shape_put_word(core_buf_t *out, const char *word) {
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(word == NULL ? "?" : word));
}

void club_shape_put_number(core_buf_t *out, uint64_t number) {
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, number);
}

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_RUNTIME) return &ev_rt_catalog;
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint16_t index = 0; system->subsystems != NULL && index < system->subsystem_count; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

static void put_system(core_buf_t *out, const ev_system *system, uint32_t number) {
    core_buf_put_str(out, core_str_from_cstr("system"));
    club_shape_put_number(out, number);
    club_shape_put_word(out, system->name);
    core_buf_put_char(out, '\n');
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        const ev_catalog *catalog = catalog_of(system, scope);
        if (catalog == NULL) continue;
        core_buf_put_str(out, core_str_from_cstr("catalog"));
        club_shape_put_word(out, system->name);
        club_shape_put_number(out, scope);
        club_shape_put_word(out, catalog->name);
        club_shape_put_number(out, catalog->entry_count);
        core_buf_put_char(out, '\n');
    }
}

static void put_kind(core_buf_t *out, const ev_application *application, uint16_t system, uint16_t kind) {
    const ev_system *declared = system < application->system_count ? application->systems[system] : NULL;
    const ev_catalog *catalog = declared == NULL ? NULL : catalog_of(declared, kind / EV_SCOPE_KINDS);
    uint16_t index = kind % EV_SCOPE_KINDS;
    bool listed = catalog != NULL && index < catalog->entry_count;
    club_shape_put_word(out, declared == NULL ? NULL : declared->name);
    club_shape_put_word(out, catalog == NULL ? NULL : catalog->name);
    club_shape_put_number(out, index);
    club_shape_put_word(out, listed ? catalog->entries[index]->name : NULL);
}

static void put_route(core_buf_t *out, const char *head, const ev_application *application, const ev_route *route) {
    core_buf_put_str(out, core_str_from_cstr(head));
    put_kind(out, application, route->from, route->from_kind);
    put_kind(out, application, route->into, route->into_kind);
    core_buf_put_char(out, '\n');
}

static void put_routes(core_buf_t *out, const ev_application *application) {
    for (uint16_t index = 0; index < application->route_count; index++) {
        put_route(out, "route", application, &application->routes[index]);
    }
    for (uint16_t index = 0; index < application->route_count; index++) {
        if (application->routes[index].backfill) put_route(out, "backfill", application, &application->routes[index]);
    }
}

size_t club_shape_write(const ev_application *application, char *out, size_t cap) {
    core_buf_t text;
    if (application == NULL || !core_buf_init(&text, out, cap)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("shape"));
    club_shape_put_word(&text, application->name);
    core_buf_put_char(&text, '\n');
    for (uint16_t index = 0; index < application->system_count; index++) {
        put_system(&text, application->systems[index], index + 1u);
    }
    put_routes(&text, application);
    for (uint16_t index = 0; application->retired != NULL && index < application->retired_count; index++) {
        put_route(&text, "retired", application, &application->retired[index]);
    }
    club_shape_put_rows(&text, application);
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}
