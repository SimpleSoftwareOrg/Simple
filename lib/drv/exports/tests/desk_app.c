#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/exports/tests/desk.h"

enum { DESK_INBOX_BYTES = 1024, ASK_FIELDS = 5, DESK_ENTRIES = 4 };

desk_state desk;

static const ev_field ask_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(desk_ask, starts), .count = 1},
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(desk_ask, stream), .count = 1},
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(desk_ask, case_id), .count = 1},
    {.name = "erase", .scalar = EV_U32, .offset = offsetof(desk_ask, erase), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(desk_ask, hash), .count = EXPORT_HASH_BYTES},
};

static const ev_entry ask_entry = {.name = "clerk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(desk_ask), .fields = ask_fields, .field_count = ASK_FIELDS};

static const ev_entry *const desk_entries[] = {&export_write_entry, &export_written_entry, &export_drop_entry, &ask_entry};
static const ev_catalog *const desk_libraries[] = {&export_library};
static const ev_catalog desk_catalog = {.name = "desk.clerk", .scope = 1, .entries = desk_entries,
                                        .entry_count = DESK_ENTRIES, .libraries = desk_libraries, .library_count = 1};

static void emit(ev_out *out, uint16_t kind, const void *record, uint32_t bytes) {
    unsigned char *reserved = ev_reserve(out, kind, bytes);
    if (reserved == NULL) return;
    memcpy(reserved, record, bytes);
    ev_commit(out);
}

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_ask ask;
    export_write write;
    export_drop drop;
    (void)view;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    if (ask.erase == 0) {
        write = (export_write){.starts = ask.starts, .stream = ask.stream, .case_id = ask.case_id, .editor = DESK_EDITOR};
        emit(out, KIND_WRITE, &write, sizeof write);
        return;
    }
    drop.starts = ask.starts;
    memcpy(drop.hash, ask.hash, sizeof drop.hash);
    emit(out, KIND_DROP, &drop, sizeof drop);
}

static void fold_start(desk_state *state) {
    state->unknown += state->waiting;
    state->expired += state->usable;
    state->waiting = 0;
    state->usable = 0;
}

static void fold_ask(desk_state *state, const unsigned char *payload) {
    desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    if (ask.erase == 0) state->waiting++;
}

static void fold_written(desk_state *state, const unsigned char *payload) {
    memcpy(&state->last, payload, sizeof state->last);
    if (state->waiting > 0) state->waiting--;
    state->written += state->last.outcome == EXPORT_OK ? 1u : 0u;
    state->usable += state->last.outcome == EXPORT_OK ? 1u : 0u;
    state->failed += state->last.outcome == EXPORT_OK ? 0u : 1u;
}

static void fold(void *context, const ev_head *head, const unsigned char *payload) {
    desk_state *state = context;
    if (head->kind == EV_KIND_STARTED) fold_start(state);
    if (head->kind == KIND_ASK) fold_ask(state, payload);
    if (head->kind == KIND_WRITTEN) fold_written(state, payload);
}

static const ev_emit ask_emits[] = {
    {.kind = KIND_WRITE, .most = 1, .entry = &export_write_entry},
    {.kind = KIND_DROP, .most = 1, .entry = &export_drop_entry},
};

static const ev_handler handlers[] = {
    {.kind = KIND_ASK, .least = sizeof(desk_ask), .entry = &ask_entry, .handle = on_ask, .emits = ask_emits, .emit_count = 2},
};

static const ev_fold folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold},
    {.kind = KIND_WRITTEN, .least = sizeof(export_written), .entry = &export_written_entry, .fold = fold},
    {.kind = KIND_ASK, .least = sizeof(desk_ask), .entry = &ask_entry, .fold = fold},
};

static const ev_selector selectors[] = {
    {.name = "clerk.book", .offset = 0, .bytes = sizeof(desk_state), .folds = folds, .fold_count = 3},
};

static const ev_module clerk = {.name = "clerk.keeper", .handlers = handlers, .handler_count = 1,
                                .selectors = selectors, .selector_count = 1, .state_bytes = sizeof(desk_state)};
static const ev_instance instances[] = {{.module = &clerk, .state = &desk, .state_bytes = sizeof desk}};
static const ev_subsystem subsystems[] = {
    {.name = "clerk", .catalog = &desk_catalog, .instances = instances, .instance_count = 1}};
static const ev_kind_ref inputs[] = {{.kind = KIND_ASK, .entry = &ask_entry}, {.kind = KIND_WRITTEN, .entry = &export_written_entry}};
static const ev_kind_ref outlets[] = {{.kind = KIND_WRITE, .entry = &export_write_entry}, {.kind = KIND_DROP, .entry = &export_drop_entry}};

static const ev_system desk_system = {
    .name = "desk", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs, .input_count = 2,
    .outlets = outlets, .outlet_count = 2, .step_bytes = DESK_STEP_BYTES, .inbox_bytes = DESK_INBOX_BYTES,
    .inbox_inputs = DESK_INBOX};
static const ev_system *const systems[] = {&desk_system};

const ev_application desk_application = {.name = "desk", .systems = systems, .system_count = 1};
