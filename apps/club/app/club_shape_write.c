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

static void put_routes(core_buf_t *out, const ev_application *application, uint16_t system) {
    for (uint16_t index = 0; index < application->route_count; index++) {
        const ev_route *route = &application->routes[index];
        if (route->from == system) put_route(out, "route", application, route);
    }
    for (uint16_t index = 0; index < application->route_count; index++) {
        const ev_route *route = &application->routes[index];
        if (route->from == system && route->backfill) put_route(out, "backfill", application, route);
    }
    for (uint16_t index = 0; application->retired != NULL && index < application->retired_count; index++) {
        const ev_route *route = &application->retired[index];
        if (route->from == system) put_route(out, "retired", application, route);
    }
}

static void put_part(core_buf_t *out, const ev_application *application, uint16_t part) {
    if (part == 0) {
        core_buf_put_str(out, core_str_from_cstr("shape"));
        club_shape_put_word(out, application->name);
        core_buf_put_char(out, '\n');
        return;
    }
    put_system(out, application->systems[part - 1u], part);
    put_routes(out, application, part - 1u);
    club_shape_put_rows(out, application->systems[part - 1u]);
}

size_t club_shape_write_part(const ev_application *application, uint16_t part, char *out, size_t cap) {
    core_buf_t text;
    if (application == NULL || part > application->system_count || !core_buf_init(&text, out, cap)) return 0;
    put_part(&text, application, part);
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

size_t club_shape_write(const ev_application *application, char *out, size_t cap) {
    core_buf_t text;
    if (application == NULL || !core_buf_init(&text, out, cap)) return 0;
    for (uint16_t part = 0; part <= application->system_count; part++) put_part(&text, application, part);
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}
