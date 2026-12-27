#include <stddef.h>
#include <string.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/sim/hostsim/tests/stream.h"

enum {
    APP_STEP_BYTES = 16 * EV_MAX_EVENT_BYTES,
    APP_INBOX_BYTES = 16 * EV_MAX_EVENT_BYTES,
    APP_INBOX_INPUTS = 2,
    APP_MEMORY_BYTES = 4 * 1024 * 1024,
    APP_SCRATCH_BYTES = 64 * 1024,
    APP_TABLE_KINDS = 64,
    APP_TABLE_REFS = 64,
    APP_TABLE_INSTANCES = 4,
    APP_BLOCK_BYTES = 512,
    APP_GROUP_STEPS = 8
};

typedef struct app_state {
    endpoints_state table;
    signin_store keys;
    stream_view view;
} app_state;

typedef struct app_room {
    evplan_kind kinds[APP_TABLE_KINDS];
    evplan_ref refs[APP_TABLE_REFS];
    evplan_instance instances[APP_TABLE_INSTANCES];
    _Alignas(16) unsigned char memory[APP_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[APP_SCRATCH_BYTES];
} app_room;

static app_state desk_state;
static app_state desk_initial;
static app_room room;
static evhost_config hosting;

static const endpoints_state table_initial = {
    .rows = {.endpoint_count = 1,
             .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP, .accepted = 1}}}};

static void no_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void fold_opened(void *state, const ev_head *head, const unsigned char *payload) {
    stream_view *view = state;
    (void)head;
    memcpy(&view->last_opened, payload, sizeof view->last_opened);
    view->opened++;
}

static void fold_viewer(void *state, const ev_head *head, const unsigned char *payload) {
    stream_view *view = state;
    (void)head;
    memcpy(&view->last_viewer, payload, sizeof view->last_viewer);
    view->viewers++;
}

static void fold_action(void *state, const ev_head *head, const unsigned char *payload) {
    stream_view *view = state;
    ui_action action;
    (void)head;
    memcpy(&action, payload, sizeof action);
    view->last_action_conn = action.conn;
    if (view->opened + view->viewers == 0) view->actions_before++;
    view->count++;
}

static void fold_closed(void *state, const ev_head *head, const unsigned char *payload) {
    stream_view *view = state;
    ui_closed note;
    (void)head;
    memcpy(&note, payload, sizeof note);
    view->last_closed = note;
    view->closed++;
    view->last_reason = note.reason;
    view->last_sent = note.sent;
    view->last_skipped = note.skipped;
    view->last_drop = note.drop_bytes;
}

static const ev_fold table_folds[] = {
    {.kind = STREAM_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = no_fold},
    {.kind = STREAM_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = no_fold},
    {.kind = STREAM_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = no_fold},
    {.kind = STREAM_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = no_fold}};

static const ev_fold view_folds[] = {
    {.kind = STREAM_UI_OPENED, .least = sizeof(ui_opened), .entry = &ui_opened_entry, .fold = fold_opened},
    {.kind = STREAM_UI_ACTION, .least = sizeof(ui_action), .entry = &ui_action_entry, .fold = fold_action},
    {.kind = STREAM_UI_CLOSED, .least = sizeof(ui_closed), .entry = &ui_closed_entry, .fold = fold_closed},
    {.kind = STREAM_UI_VIEWER, .least = sizeof(ui_viewer), .entry = &ui_viewer_entry, .fold = fold_viewer}};

static const ev_selector desk_selectors[] = {
    {.name = "desk.table", .offset = offsetof(app_state, table), .bytes = sizeof(endpoints_state),
     .folds = table_folds, .fold_count = sizeof table_folds / sizeof table_folds[0]},
    {.name = "desk.keys", .offset = offsetof(app_state, keys), .bytes = sizeof(signin_store)},
    {.name = "desk.view", .offset = offsetof(app_state, view), .bytes = sizeof(stream_view),
     .folds = view_folds, .fold_count = sizeof view_folds / sizeof view_folds[0]}};

static const ev_module desk_module = {.name = "desk.stream", .selectors = desk_selectors,
                                      .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
                                      .state_bytes = sizeof(app_state)};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &desk_state, .initial = &desk_initial, .state_bytes = sizeof(app_state)}};

static const ev_entry *const desk_entries[] = {&http_received_entry, &http_refused_entry, &http_closed_entry,
                                               &signin_issuer_entry, &ui_opened_entry,    &ui_action_entry,
                                               &ui_closed_entry,     &ui_viewer_entry};

static const ev_catalog *const desk_libraries[] = {&http_library, &signin_library, &ui_library};

static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                        .entry_count = sizeof desk_entries / sizeof desk_entries[0],
                                        .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};

static const ev_subsystem desk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref desk_inputs[] = {
    {.kind = STREAM_RECEIVED, .entry = &http_received_entry}, {.kind = STREAM_REFUSED, .entry = &http_refused_entry},
    {.kind = STREAM_CLOSED, .entry = &http_closed_entry},     {.kind = STREAM_ISSUER, .entry = &signin_issuer_entry},
    {.kind = STREAM_UI_OPENED, .entry = &ui_opened_entry},    {.kind = STREAM_UI_ACTION, .entry = &ui_action_entry},
    {.kind = STREAM_UI_CLOSED, .entry = &ui_closed_entry},    {.kind = STREAM_UI_VIEWER, .entry = &ui_viewer_entry}};

static const ev_system desk_front = {
    .name = "front", .subsystems = desk_subsystems, .subsystem_count = 1,
    .inputs = desk_inputs, .input_count = sizeof desk_inputs / sizeof desk_inputs[0],
    .step_bytes = APP_STEP_BYTES, .inbox_bytes = APP_INBOX_BYTES, .inbox_inputs = APP_INBOX_INPUTS};

static const ev_system *const desk_systems[] = {&desk_front};

static const ev_application stream_app = {.name = "streamdemo", .systems = desk_systems, .system_count = 1};

void uikit_app_reset(uint32_t pad, uint32_t twice) {
    memset(&desk_state, 0, sizeof desk_state);
    memset(&desk_initial, 0, sizeof desk_initial);
    desk_initial.table = table_initial;
    desk_initial.view.pad = pad;
    desk_initial.view.twice = twice;
}

const evhost_config *uikit_app_hosting(void) {
    memset(&room, 0, sizeof room);
    memset(&hosting, 0, sizeof hosting);
    hosting.application = &stream_app;
    hosting.tables = (evplan_tables){room.kinds, APP_TABLE_KINDS, room.refs, APP_TABLE_REFS, room.instances,
                                     APP_TABLE_INSTANCES};
    hosting.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    hosting.scratch = room.scratch;
    hosting.scratch_bytes = sizeof room.scratch;
    hosting.group_bytes = APP_STEP_BYTES;
    hosting.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    hosting.block_bytes = APP_BLOCK_BYTES;
    hosting.group_steps = APP_GROUP_STEPS;
    return &hosting;
}
