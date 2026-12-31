#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_viber_app.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    POSTING_VIBER_FRONT_SCOPE = 1,
    POSTING_VIBER_FRONT_REQUEST = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 0,
    POSTING_VIBER_FRONT_VERDICT = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 1,
    POSTING_VIBER_FRONT_REPLY = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 2,
    POSTING_VIBER_FRONT_DECLARE = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 3,
    POSTING_VIBER_FRONT_RECEIVED = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 4,
    POSTING_VIBER_FRONT_REFUSED = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 5,
    POSTING_VIBER_FRONT_CLOSED = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 6,
    POSTING_VIBER_FRONT_ISSUER = POSTING_VIBER_FRONT_SCOPE * EV_SCOPE_KINDS + 7,
    POSTING_VIBER_PLAN_KINDS = 1024,
    POSTING_VIBER_PLAN_REFS = 4096,
    POSTING_VIBER_PLAN_INSTANCES = 256,
    POSTING_VIBER_GROUP_BYTES = 4194304,
    POSTING_VIBER_WINDOW_BYTES = 73728,
    POSTING_VIBER_MEMORY_BYTES = 8388608,
    POSTING_VIBER_SCRATCH_BYTES = 1048576,
    POSTING_VIBER_HEAD_ROWS = 64
};

typedef struct posting_viber_front_state {
    endpoints_state table;
    signin_store keys;
} posting_viber_front_state;

typedef struct posting_viber_room {
    evplan_kind kinds[POSTING_VIBER_PLAN_KINDS];
    evplan_ref refs[POSTING_VIBER_PLAN_REFS];
    evplan_instance instances[POSTING_VIBER_PLAN_INSTANCES];
    _Alignas(16) unsigned char memory[POSTING_VIBER_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[POSTING_VIBER_SCRATCH_BYTES];
    evlink_head heads[POSTING_VIBER_HEAD_ROWS];
} posting_viber_room;

static const char viber_app_credentials[] =
    "ACCESS_ISSUER=https://issuer.example\n"
    "ACCESS_AUDIENCE=demo-audience\n"
    "ACCESS_MODE=enforce\n"
    "VIBER_AUTH_TOKEN=fake-viber-token-0123456789\n"
    "VIBER_AUTH_TOKEN_HOSTS=chatapi.viber.com\n";

static const char viber_app_token_text[] = "fake-viber-token-0123456789";

static posting_viber_room app_room;
static posting_viber_front_state app_front_state;
static posting_viber_seen app_seen;
static hostsim app_sim;
static evhost_config app_hosting;
static root_config app_root;
static char app_answer[512];
static uint16_t app_answer_status = 200;

static const posting_viber_front_state app_front_initial = {
    .table = {
        .own = {.system = POSTING_VIBER_APP_FRONT + 1u, .slot = POSTING_VIBER_FRONT_SCOPE},
        .rows = {
            .endpoint_count = 1,
            .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                           .accepted = 1}}
        }
    }
};

static const ev_entry *const app_front_entries[] = {
    &call_request_7_entry, &endpoints_verdict_entry, &call_reply_entry, &declare_row_entry,
    &http_received_entry, &http_refused_entry, &http_closed_entry, &signin_issuer_entry
};

static const ev_catalog *const app_front_libraries[] = {
    &call_library, &endpoints_library, &declare_library, &http_library, &signin_library
};

static const ev_catalog app_front_catalog = {
    .name = "viberfront.mcp", .scope = POSTING_VIBER_FRONT_SCOPE, .entries = app_front_entries,
    .entry_count = sizeof app_front_entries / sizeof app_front_entries[0],
    .libraries = app_front_libraries,
    .library_count = sizeof app_front_libraries / sizeof app_front_libraries[0]
};

static void app_front_noop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_emit app_front_emits[] = {
    {.kind = POSTING_VIBER_FRONT_REQUEST, .most = 1, .entry = &call_request_7_entry},
    {.kind = POSTING_VIBER_FRONT_VERDICT, .most = 1, .entry = &endpoints_verdict_entry}
};

static const ev_handler app_front_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = app_front_noop, .emits = app_front_emits, .emit_count = 2},
    {.kind = POSTING_VIBER_FRONT_REPLY, .least = sizeof(call_reply), .entry = &call_reply_entry,
     .handle = app_front_noop},
    {.kind = POSTING_VIBER_FRONT_DECLARE, .least = sizeof(declare_row), .entry = &declare_row_entry,
     .handle = app_front_noop},
    {.kind = POSTING_VIBER_FRONT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .handle = app_front_noop},
    {.kind = POSTING_VIBER_FRONT_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry,
     .handle = app_front_noop},
    {.kind = POSTING_VIBER_FRONT_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry,
     .handle = app_front_noop},
    {.kind = POSTING_VIBER_FRONT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .handle = app_front_noop}
};

static const ev_selector app_front_selectors[] = {
    {.name = "mcp.viberfront_endpoints", .offset = offsetof(posting_viber_front_state, table),
     .bytes = sizeof(endpoints_state)},
    {.name = "mcp.viberfront_keys", .offset = offsetof(posting_viber_front_state, keys),
     .bytes = sizeof(signin_store)}
};

static const ev_module app_front_module = {
    .name = "mcp.viberfront", .handlers = app_front_handlers,
    .handler_count = sizeof app_front_handlers / sizeof app_front_handlers[0],
    .selectors = app_front_selectors,
    .selector_count = sizeof app_front_selectors / sizeof app_front_selectors[0],
    .state_bytes = sizeof(posting_viber_front_state)
};

static const ev_instance app_front_instances[] = {
    {.module = &app_front_module, .state = &app_front_state, .initial = &app_front_initial,
     .state_bytes = sizeof(posting_viber_front_state)}
};

static const ev_subsystem app_front_subsystems[] = {
    {.name = "mcp", .catalog = &app_front_catalog, .instances = app_front_instances, .instance_count = 1}
};

static const ev_kind_ref app_front_inputs[] = {
    {POSTING_VIBER_FRONT_RECEIVED, &http_received_entry},
    {POSTING_VIBER_FRONT_REFUSED, &http_refused_entry},
    {POSTING_VIBER_FRONT_CLOSED, &http_closed_entry},
    {POSTING_VIBER_FRONT_ISSUER, &signin_issuer_entry}
};

static const ev_system app_front_system = {
    .name = "viberfront", .subsystems = app_front_subsystems, .subsystem_count = 1,
    .inputs = app_front_inputs, .input_count = sizeof app_front_inputs / sizeof app_front_inputs[0],
    .step_bytes = 262144, .inbox_bytes = 65536, .inbox_inputs = 8
};

static const ev_subsystem app_venue_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog, .instances = NULL, .instance_count = 0},
    {.name = "people", .catalog = &people_catalog, .instances = NULL, .instance_count = 0}
};

static const ev_kind_ref app_venue_inputs[] = {
    {CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry},
    {CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry},
    {CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry},
    {PEOPLE_ADDED, &people_added_entry},
    {PEOPLE_EMAIL_SET, &people_email_set_entry},
    {PEOPLE_REMOVED, &people_removed_entry},
    {PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry}
};

static const ev_system app_venue_system = {
    .name = "vibervenue", .subsystems = app_venue_subsystems, .subsystem_count = 2,
    .inputs = app_venue_inputs, .input_count = sizeof app_venue_inputs / sizeof app_venue_inputs[0],
    .step_bytes = 65536, .inbox_bytes = 32768, .inbox_inputs = 8
};

static const ev_subsystem app_inbox_subsystems[] = {
    {.name = "mail", .catalog = &mail_catalog, .instances = NULL, .instance_count = 0}
};

static const ev_kind_ref app_inbox_inputs[] = {
    {MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry}
};

static const ev_system app_inbox_system = {
    .name = "viberinbox", .subsystems = app_inbox_subsystems, .subsystem_count = 1,
    .inputs = app_inbox_inputs, .input_count = 1,
    .step_bytes = 65536, .inbox_bytes = 65536, .inbox_inputs = 1
};

static const ev_route app_routes[] = {
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_SET, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry, false},
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_NAMED, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry, false},
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_SLUGGED, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry, false},
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_REMOVED, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry, false},
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_CONTENT_SET, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry, false},
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_TICKETS_SET, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry, false},
    {POSTING_VIBER_APP_VENUE, CALENDAR_EVENT_IMAGES_SET, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry, false},
    {POSTING_VIBER_APP_FRONT, POSTING_VIBER_FRONT_REQUEST, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_CALL_REQUEST_7, &call_request_7_entry, false},
    {POSTING_VIBER_APP_FRONT, POSTING_VIBER_FRONT_VERDICT, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
    {POSTING_VIBER_APP_POSTING, EDITORIAL_CALL_REPLY, POSTING_VIBER_APP_FRONT,
     POSTING_VIBER_FRONT_REPLY, &call_reply_entry, false},
    {POSTING_VIBER_APP_POSTING, EDITORIAL_DECLARE_ROW, POSTING_VIBER_APP_FRONT,
     POSTING_VIBER_FRONT_DECLARE, &declare_row_entry, false},
    {POSTING_VIBER_APP_POSTING, CHANNELS_CALL_REPLY, POSTING_VIBER_APP_FRONT,
     POSTING_VIBER_FRONT_REPLY, &call_reply_entry, false},
    {POSTING_VIBER_APP_POSTING, CHANNELS_DECLARE_ROW, POSTING_VIBER_APP_FRONT,
     POSTING_VIBER_FRONT_DECLARE, &declare_row_entry, false},
    {POSTING_VIBER_APP_POSTING, ASSIST_CALL_REPLY, POSTING_VIBER_APP_FRONT,
     POSTING_VIBER_FRONT_REPLY, &call_reply_entry, false},
    {POSTING_VIBER_APP_POSTING, ASSIST_DECLARE_ROW, POSTING_VIBER_APP_FRONT,
     POSTING_VIBER_FRONT_DECLARE, &declare_row_entry, false},
    {POSTING_VIBER_APP_VENUE, PEOPLE_ADDED, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry, false},
    {POSTING_VIBER_APP_VENUE, PEOPLE_EMAIL_SET, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry, false},
    {POSTING_VIBER_APP_VENUE, PEOPLE_REMOVED, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry, false},
    {POSTING_VIBER_APP_VENUE, PEOPLE_OWNERS_SEEDED, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry, false},
    {POSTING_VIBER_APP_INBOX, MAIL_WAITING_FOR_POSTING, POSTING_VIBER_APP_POSTING,
     POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry, false}
};

static const ev_system *const app_systems[] = {
    &posting_system, &app_venue_system, &app_front_system, &app_inbox_system
};

static const ev_application app_application = {
    .name = "postingviber", .systems = app_systems, .system_count = 4,
    .routes = app_routes, .route_count = sizeof app_routes / sizeof app_routes[0]
};

static const root_binding app_bindings[] = {
    {.system = POSTING_VIBER_APP_POSTING, .kind = EDITORIAL_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = EDITORIAL_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = CHANNELS_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = CHANNELS_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = ASSIST_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = ASSIST_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = POSTING_VIBER_APP_POSTING, .kind = CHANNELS_OUTCALL_REQUEST,
     .reply = CHANNELS_OUTCALL_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = POSTING_VIBER_APP_POSTING, .kind = EDITORIAL_IO_BLOB_PART,
     .reply = EDITORIAL_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = POSTING_VIBER_APP_POSTING, .kind = EDITORIAL_IO_BLOB_CLOSE,
     .reply = EDITORIAL_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = POSTING_VIBER_APP_POSTING, .kind = ASSIST_IO_BLOB_PART,
     .reply = ASSIST_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = POSTING_VIBER_APP_POSTING, .kind = ASSIST_IO_BLOB_CLOSE,
     .reply = ASSIST_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = POSTING_VIBER_APP_FRONT, .kind = POSTING_VIBER_FRONT_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = POSTING_VIBER_APP_FRONT, .kind = POSTING_VIBER_FRONT_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = POSTING_VIBER_APP_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET}
};

static void app_copy(char *dest, size_t cap, core_str_t source, size_t *length) {
    size_t keep = source.len < cap ? source.len : cap;
    if (source.ptr != NULL && keep > 0u) memcpy(dest, source.ptr, keep);
    *length = keep;
}

static void app_capture(const https_wire *wire) {
    app_copy(app_seen.method, sizeof app_seen.method, wire->method, &app_seen.method_len);
    app_copy(app_seen.host, sizeof app_seen.host, wire->host, &app_seen.host_len);
    app_copy(app_seen.path, sizeof app_seen.path, wire->path, &app_seen.path_len);
    app_copy(app_seen.body, sizeof app_seen.body, wire->body, &app_seen.body_len);
    app_seen.header_count = wire->header_count <= POSTING_VIBER_APP_HEADERS
                                ? wire->header_count : POSTING_VIBER_APP_HEADERS;
    for (uint32_t idx = 0; idx < app_seen.header_count; idx++) {
        app_copy(app_seen.header_name[idx], sizeof app_seen.header_name[idx], wire->header_names[idx],
                 &app_seen.header_name_len[idx]);
        app_copy(app_seen.header_value[idx], sizeof app_seen.header_value[idx], wire->header_values[idx],
                 &app_seen.header_value_len[idx]);
    }
}

static https_outcome app_serve(void *context, const https_exchange *call, https_reply *reply) {
    size_t length = strlen(app_answer);
    (void)context;
    app_seen.calls++;
    app_capture(call->wire);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    reply->exchanged = 1;
    reply->status = app_answer_status;
    reply->body_len = length;
    if (length > 0u) memcpy(call->answer, app_answer, length);
    return HTTPS_ANSWERED;
}

static void app_template(void) {
    memset(&app_hosting, 0, sizeof app_hosting);
    app_hosting.application = &app_application;
    app_hosting.tables = (evplan_tables){app_room.kinds, POSTING_VIBER_PLAN_KINDS,
                                         app_room.refs, POSTING_VIBER_PLAN_REFS,
                                         app_room.instances, POSTING_VIBER_PLAN_INSTANCES};
    app_hosting.memory = (evhost_memory){app_room.memory, sizeof app_room.memory};
    app_hosting.scratch = app_room.scratch;
    app_hosting.scratch_bytes = sizeof app_room.scratch;
    app_hosting.group_bytes = POSTING_VIBER_GROUP_BYTES;
    app_hosting.window_bytes = POSTING_VIBER_WINDOW_BYTES;
    app_hosting.block_bytes = 4096;
    app_hosting.group_steps = 8;
    app_hosting.head_rows = app_room.heads;
    app_hosting.head_cap = POSTING_VIBER_HEAD_ROWS;
}

static void app_config(void) {
    memset(&app_root, 0, sizeof app_root);
    app_root.host = &app_hosting;
    app_root.program = "postingviber";
    app_root.bindings = app_bindings;
    app_root.binding_count = sizeof app_bindings / sizeof app_bindings[0];
    app_root.front = POSTING_VIBER_APP_FRONT;
    app_root.issuer_kind = POSTING_VIBER_FRONT_ISSUER;
    app_root.keys_selector = "mcp.viberfront_keys";
    app_root.endpoints_selector = "mcp.viberfront_endpoints";
}

const char *posting_viber_app_token(void) {
    return viber_app_token_text;
}

static const hostsim_serve_ops app_serve_ops = {.serve = app_serve};

bool posting_viber_app_boot(void) {
    hostsim_config given;
    memset(&app_seen, 0, sizeof app_seen);
    memset(&app_front_state, 0, sizeof app_front_state);
    memset(&app_sim, 0, sizeof app_sim);
    app_answer_status = 200;
    memset(app_answer, 0, sizeof app_answer);
    memcpy(app_answer, "{\"status\":0,\"status_message\":\"ok\",\"message_token\":5741311803571721087}",
           strlen("{\"status\":0,\"status_message\":\"ok\",\"message_token\":5741311803571721087}"));
    app_template();
    app_config();
    given = (hostsim_config){.root = &app_root, .credentials = viber_app_credentials, .serve = &app_serve_ops};
    if (!hostsim_init(&app_sim, &given)) return false;
    return hostsim_start(&app_sim) == HOSTSIM_RUNNING;
}

bool posting_viber_app_restart(void) {
    return hostsim_start(&app_sim) == HOSTSIM_RUNNING;
}

int32_t posting_viber_app_stop(void) {
    return hostsim_stop(&app_sim);
}

int32_t posting_viber_app_run(uint64_t millis) {
    return hostsim_run_for(&app_sim, millis);
}

static bool app_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    if (evhost_push(&app_sim.memory.host, &input) != EVHOST_OK) return false;
    return hostsim_turn(&app_sim) == HOSTSIM_RUNNING && hostsim_settle(&app_sim) == HOSTSIM_RUNNING;
}

bool posting_viber_app_push(uint16_t kind, const void *payload, uint32_t len) {
    return app_push(POSTING_VIBER_APP_POSTING, kind, payload, len);
}

bool posting_viber_app_push_venue(uint16_t kind, const void *payload, uint32_t len) {
    return app_push(POSTING_VIBER_APP_VENUE, kind, payload, len);
}

hostsim *posting_viber_app_host(void) {
    return &app_sim;
}

const posting_viber_seen *posting_viber_app_seen(void) {
    return &app_seen;
}

void posting_viber_app_seen_reset(void) {
    memset(&app_seen, 0, sizeof app_seen);
}

void posting_viber_app_answer(uint16_t status, const char *body) {
    size_t length = body != NULL ? strlen(body) : 0u;
    app_answer_status = status;
    memset(app_answer, 0, sizeof app_answer);
    if (length > sizeof app_answer - 1u) length = sizeof app_answer - 1u;
    if (length > 0u) memcpy(app_answer, body, length);
}

