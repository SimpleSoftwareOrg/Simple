#include <string.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/sim/uiline/tests/uiline_desk.h"

enum {
    DESK_STEP_BYTES = 16 * EV_MAX_EVENT_BYTES,
    DESK_INBOX_BYTES = 16 * EV_MAX_EVENT_BYTES,
    DESK_INBOX_INPUTS = 2,
    DESK_MEMORY_BYTES = 4 * 1024 * 1024,
    DESK_SCRATCH_BYTES = 64 * 1024,
    DESK_KINDS = 64,
    DESK_REFS = 64,
    DESK_INSTANCES = 4,
    DESK_BLOCK_BYTES = 512,
    DESK_GROUP_STEPS = 8
};

typedef struct desk_all {
    endpoints_state table;
    signin_store keys;
    uilinedesk_view view;
} desk_all;

typedef struct desk_room {
    evplan_kind kinds[DESK_KINDS];
    evplan_ref refs[DESK_REFS];
    evplan_instance instances[DESK_INSTANCES];
    _Alignas(16) unsigned char memory[DESK_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[DESK_SCRATCH_BYTES];
} desk_room;

static desk_all desk_state;
static desk_room room;
static evhost_config hosting;

static const desk_all desk_initial = {
    .table = {.rows = {.endpoint_count = 1,
                       .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                                      .accepted = 1}}}}};

static void fold_nothing(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void fold_opened(void *state, const ev_head *head, const unsigned char *payload) {
    uilinedesk_view *view = state;
    (void)head;
    (void)payload;
    view->opened++;
}

static void fold_action(void *state, const ev_head *head, const unsigned char *payload) {
    uilinedesk_view *view = state;
    (void)head;
    (void)payload;
    view->count++;
}

static void fold_closed(void *state, const ev_head *head, const unsigned char *payload) {
    uilinedesk_view *view = state;
    ui_closed note;
    (void)head;
    memcpy(&note, payload, sizeof note);
    view->closed++;
    view->last_reason = note.reason;
}

static const ev_fold table_folds[] = {
    {.kind = UILINEDESK_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = fold_nothing},
    {.kind = UILINEDESK_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = fold_nothing},
    {.kind = UILINEDESK_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = fold_nothing},
    {.kind = UILINEDESK_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = fold_nothing}};

static const ev_fold view_folds[] = {
    {.kind = UILINEDESK_UI_OPENED, .least = sizeof(ui_opened), .entry = &ui_opened_entry, .fold = fold_opened},
    {.kind = UILINEDESK_UI_ACTION, .least = sizeof(ui_action), .entry = &ui_action_entry, .fold = fold_action},
    {.kind = UILINEDESK_UI_CLOSED, .least = sizeof(ui_closed), .entry = &ui_closed_entry, .fold = fold_closed}};

static const ev_selector desk_selectors[] = {
    {.name = "desk.table", .offset = offsetof(desk_all, table), .bytes = sizeof(endpoints_state),
     .folds = table_folds, .fold_count = sizeof table_folds / sizeof table_folds[0]},
    {.name = "desk.keys", .offset = offsetof(desk_all, keys), .bytes = sizeof(signin_store)},
    {.name = "desk.view", .offset = offsetof(desk_all, view), .bytes = sizeof(uilinedesk_view),
     .folds = view_folds, .fold_count = sizeof view_folds / sizeof view_folds[0]}};

static const ev_module desk_module = {.name = "desk.line", .selectors = desk_selectors,
                                      .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
                                      .state_bytes = sizeof(desk_all)};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &desk_state, .initial = &desk_initial, .state_bytes = sizeof(desk_all)}};

static const ev_entry *const desk_entries[] = {&http_received_entry, &http_refused_entry, &http_closed_entry,
                                               &signin_issuer_entry, &ui_opened_entry,    &ui_action_entry,
                                               &ui_closed_entry};

static const ev_catalog *const desk_libraries[] = {&http_library, &signin_library, &ui_library};

static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                        .entry_count = sizeof desk_entries / sizeof desk_entries[0],
                                        .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};

static const ev_subsystem desk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref desk_inputs[] = {
    {.kind = UILINEDESK_RECEIVED, .entry = &http_received_entry},
    {.kind = UILINEDESK_REFUSED, .entry = &http_refused_entry},
    {.kind = UILINEDESK_CLOSED, .entry = &http_closed_entry},
    {.kind = UILINEDESK_ISSUER, .entry = &signin_issuer_entry},
    {.kind = UILINEDESK_UI_OPENED, .entry = &ui_opened_entry},
    {.kind = UILINEDESK_UI_ACTION, .entry = &ui_action_entry},
    {.kind = UILINEDESK_UI_CLOSED, .entry = &ui_closed_entry}};

static const ev_system desk_front = {
    .name = "front", .subsystems = desk_subsystems, .subsystem_count = 1,
    .inputs = desk_inputs, .input_count = sizeof desk_inputs / sizeof desk_inputs[0],
    .step_bytes = DESK_STEP_BYTES, .inbox_bytes = DESK_INBOX_BYTES, .inbox_inputs = DESK_INBOX_INPUTS};

static const ev_system *const desk_systems[] = {&desk_front};

static const ev_application desk_app = {.name = "linedemo", .systems = desk_systems, .system_count = 1};

const evhost_config *uilinedesk_hosting(void) {
    memset(&room, 0, sizeof room);
    memset(&desk_state, 0, sizeof desk_state);
    hosting = (evhost_config){
        .application = &desk_app,
        .tables = {room.kinds, DESK_KINDS, room.refs, DESK_REFS, room.instances, DESK_INSTANCES},
        .memory = {.bytes = room.memory, .size = sizeof room.memory},
        .scratch = room.scratch, .scratch_bytes = sizeof room.scratch,
        .group_bytes = DESK_STEP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES,
        .block_bytes = DESK_BLOCK_BYTES, .group_steps = DESK_GROUP_STEPS};
    return &hosting;
}
