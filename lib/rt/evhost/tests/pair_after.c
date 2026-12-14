#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/pair.h"

static const ev_field flag_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(pair_note, value), .count = 1},
};

static const ev_entry flag_raised_entry = {.name = "flag.raised", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                           .fixed_bytes = sizeof(pair_note), .fields = flag_fields, .field_count = 1};

static const ev_entry *const flag_entries[] = {&flag_raised_entry};
static const ev_entry *const back_grown_entries[] = {&desk_order_entry, &flag_raised_entry};
static const ev_entry *const audit_grown_entries[] = {&desk_order_entry, &flag_raised_entry};

static const ev_catalog front_flag_catalog = {.name = "front.flag", .scope = 2, .entries = flag_entries,
                                              .entry_count = 1};
static const ev_catalog back_grown_catalog = {.name = "back.foreign", .scope = EV_SCOPE_FOREIGN,
                                              .entries = back_grown_entries, .entry_count = 2};
static const ev_catalog audit_grown_catalog = {.name = "audit.foreign", .scope = EV_SCOPE_FOREIGN,
                                               .entries = audit_grown_entries, .entry_count = 2};

static void raiser_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started started;
    pair_note note;
    unsigned char *bytes;
    (void)view;
    (void)head;
    memcpy(&started, payload, sizeof started);
    note.value = started.starts;
    bytes = ev_reserve(out, FLAG_RAISED, sizeof note);
    if (bytes == NULL) return;
    memcpy(bytes, &note, sizeof note);
    ev_commit(out);
}

static const ev_emit raiser_emits[] = {{.kind = FLAG_RAISED, .most = 1, .entry = &flag_raised_entry}};

static const ev_handler raiser_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = raiser_on_started, .emits = raiser_emits, .emit_count = 1},
};

static const ev_module flag_raiser_module = {.name = "flag.raiser", .handlers = raiser_handlers, .handler_count = 1};

static const ev_instance raiser_instances[] = {{.module = &flag_raiser_module}};

static const ev_subsystem flag_subsystem = {.name = "flag", .catalog = &front_flag_catalog,
                                            .instances = raiser_instances, .instance_count = 1};

static ev_system front_after_system;
static ev_system back_after_system;
static ev_system audit_after_system;
static ev_subsystem front_after_list[2];
static const ev_system *after_systems[3];
static ev_application after_application;

static const ev_route after_routes[] = {
    {.from = FRONT, .from_kind = DESK_ORDER, .into = BACK, .into_kind = BACK_ORDER, .entry = &desk_order_entry},
    {.from = BACK, .from_kind = WORK_DONE, .into = FRONT, .into_kind = FRONT_DONE, .entry = &work_done_entry},
    {.from = FRONT, .from_kind = DESK_ORDER, .into = AUDIT, .into_kind = AUDIT_ORDER, .entry = &desk_order_entry},
    {.from = FRONT, .from_kind = FLAG_RAISED, .into = BACK, .into_kind = BACK_FLAG, .entry = &flag_raised_entry},
    {.from = FRONT, .from_kind = FLAG_RAISED, .into = AUDIT, .into_kind = AUDIT_FLAG, .entry = &flag_raised_entry},
};

const ev_application *pair_after_application(void) {
    const ev_system *const *trio = trio_late_application.systems;
    front_after_list[0] = trio[FRONT]->subsystems[0];
    front_after_list[1] = flag_subsystem;
    front_after_system = *trio[FRONT];
    front_after_system.subsystems = front_after_list;
    front_after_system.subsystem_count = 2;
    back_after_system = *trio[BACK];
    back_after_system.foreign = &back_grown_catalog;
    audit_after_system = *trio[AUDIT];
    audit_after_system.foreign = &audit_grown_catalog;
    after_systems[FRONT] = &front_after_system;
    after_systems[BACK] = &back_after_system;
    after_systems[AUDIT] = &audit_after_system;
    after_application = (ev_application){.name = "trio", .systems = after_systems, .system_count = 3,
                                         .routes = after_routes, .route_count = 5};
    return &after_application;
}
