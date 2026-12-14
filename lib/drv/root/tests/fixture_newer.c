#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/tests/fixture.h"

enum { LATER_MARK = EV_SCOPE_KINDS + 0 };

typedef struct later_mark {
    uint64_t starts;
} later_mark;

static const ev_field mark_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(later_mark, starts), .count = 1},
};

static const ev_entry later_mark_entry = {.name = "marks.raised", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                          .fixed_bytes = sizeof(later_mark), .fields = mark_fields, .field_count = 1};

static const ev_entry *const mark_entries[] = {&later_mark_entry};

static const ev_catalog later_catalog = {.name = "later.marks", .scope = 1, .entries = mark_entries,
                                         .entry_count = 1};

static void marker_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started started;
    later_mark mark;
    unsigned char *bytes;
    (void)view;
    (void)head;
    memcpy(&started, payload, sizeof started);
    mark.starts = started.starts;
    bytes = ev_reserve(out, LATER_MARK, sizeof mark);
    if (bytes == NULL) return;
    memcpy(bytes, &mark, sizeof mark);
    ev_commit(out);
}

static const ev_emit marker_emits[] = {{.kind = LATER_MARK, .most = 1, .entry = &later_mark_entry}};

static const ev_handler marker_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = marker_on_started, .emits = marker_emits, .emit_count = 1},
};

static const ev_module later_marker_module = {.name = "marks.marker", .handlers = marker_handlers,
                                              .handler_count = 1};

static const ev_instance marker_instances[] = {{.module = &later_marker_module}};

static const ev_subsystem later_subsystems[] = {
    {.name = "marks", .catalog = &later_catalog, .instances = marker_instances, .instance_count = 1}};

static const ev_system later_system = {.name = "later", .subsystems = later_subsystems, .subsystem_count = 1,
                                       .step_bytes = FX_STEP_BYTES};

static const ev_system *newer_systems[2];
static ev_application newer_application;

const ev_application *fx_newer_application(void) {
    newer_systems[0] = fx_application.systems[0];
    newer_systems[1] = &later_system;
    newer_application = fx_application;
    newer_application.systems = newer_systems;
    newer_application.system_count = 2;
    return &newer_application;
}
