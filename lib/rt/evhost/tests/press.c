#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "lib/rt/evhost/tests/press.h"
#include "lib/sim/testfit/testfit.h"

enum { PRESS_STEP_BYTES = 4096, PRESS_INBOX_BYTES = 2048, PRESS_INBOX_INPUTS = 16 };

static press_book press_state;
static shelf_book shelf_state;

static const ev_field fact_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(press_fact, value), .count = 1},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(press_fact, act), .count = 1},
};
static const ev_field number_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(press_number, number), .count = 1},
};

static const ev_entry note_entry = {.name = "desk.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(press_fact), .fields = fact_fields, .field_count = 2};
static const ev_entry fact_entry = {.name = "desk.fact", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(press_fact), .fields = fact_fields, .field_count = 2};
static const ev_entry lost_entry = {.name = "desk.lost", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(press_number), .fields = number_fields, .field_count = 1};
static const ev_entry heard_entry = {.name = "board.heard", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                     .fixed_bytes = sizeof(press_number), .fields = number_fields, .field_count = 1};

static const ev_entry *const desk_entries[] = {&note_entry, &fact_entry, &lost_entry};
static const ev_entry *const board_entries[] = {&heard_entry};
static const ev_entry *const routed_entries[] = {&note_entry, &fact_entry};

static const ev_catalog desk_catalog = {.name = "press.desk", .scope = 1, .entries = desk_entries, .entry_count = 3};
static const ev_catalog board_catalog = {.name = "shelf.board", .scope = 1, .entries = board_entries, .entry_count = 1};
static const ev_catalog early_foreign = {.name = "shelf.foreign", .scope = EV_SCOPE_FOREIGN, .entries = routed_entries,
                                         .entry_count = 1};
static const ev_catalog shelf_foreign = {.name = "shelf.foreign", .scope = EV_SCOPE_FOREIGN, .entries = routed_entries,
                                         .entry_count = 2};

static void press_emit_number(ev_out *out, uint16_t kind, uint64_t number) {
    press_number event = {.number = number};
    unsigned char *place = ev_reserve(out, kind, sizeof event);
    if (place == NULL) return;
    memcpy(place, &event, sizeof event);
    ev_commit(out);
}

static void press_on_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_step_refused refused;
    (void)view;
    memcpy(&refused, payload, sizeof refused);
    if (refused.origin_seq != 0) press_emit_number(out, PRESS_LOST, head->cause);
}

static void press_fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    press_book *book = state;
    ev_step_refused refused;
    memcpy(&refused, payload, sizeof refused);
    book->refusals++;
    book->folded_cause += head->cause;
    book->refused_seq = refused.origin_seq;
}

static void press_fold_lost(void *state, const ev_head *head, const unsigned char *payload) {
    press_book *book = state;
    press_number event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    book->lost++;
    book->handled_cause += event.number;
}

static void shelf_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    press_fact fact;
    (void)view;
    memcpy(&fact, payload, sizeof fact);
    if (fact.act == PRESS_TELL) press_emit_number(out, SHELF_HEARD, ev_source_seq(head));
    if (fact.act == PRESS_REFUSE) testfit_sure(ev_reserve(out, SHELF_NOTE, sizeof fact) == NULL);
}

static void shelf_add(shelf_book *book, const ev_head *head, uint64_t source, uint64_t heard) {
    shelf_row row = {.kind = head->kind, .seq = head->seq, .source = source, .heard = heard, .time_us = head->time_us};
    if (book->count < SHELF_ROWS) book->rows[book->count] = row;
    book->count++;
}

static void shelf_fold_routed(void *state, const ev_head *head, const unsigned char *payload) {
    shelf_book *book = state;
    press_fact fact;
    memcpy(&fact, payload, sizeof fact);
    shelf_add(book, head, ev_source_seq(head), 0);
    if (head->kind != SHELF_FACT || ev_source_seq(head) < book->kept_source) return;
    book->kept_source = ev_source_seq(head);
    book->kept_value = fact.value;
}

static void shelf_fold_heard(void *state, const ev_head *head, const unsigned char *payload) {
    press_number event;
    memcpy(&event, payload, sizeof event);
    shelf_add(state, head, 0, event.number);
}

static void shelf_fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    shelf_book *book = state;
    (void)head;
    (void)payload;
    book->refusals++;
}

static const ev_emit lost_emits[] = {{.kind = PRESS_LOST, .most = 1, .entry = &lost_entry}};
static const ev_emit heard_emits[] = {{.kind = SHELF_HEARD, .most = 1, .entry = &heard_entry}};

static const ev_handler press_handlers[] = {
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = press_on_refused, .emits = lost_emits, .emit_count = 1},
};
static const ev_handler shelf_handlers[] = {
    {.kind = SHELF_FACT, .least = sizeof(press_fact), .entry = &fact_entry, .handle = shelf_on_fact,
     .emits = heard_emits, .emit_count = 1},
};

static const ev_fold press_folds[] = {
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = press_fold_refused},
    {.kind = PRESS_LOST, .least = sizeof(press_number), .entry = &lost_entry, .fold = press_fold_lost},
};
static const ev_fold shelf_folds[] = {
    {.kind = SHELF_NOTE, .least = sizeof(press_fact), .entry = &note_entry, .fold = shelf_fold_routed},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = shelf_fold_refused},
    {.kind = SHELF_HEARD, .least = sizeof(press_number), .entry = &heard_entry, .fold = shelf_fold_heard},
    {.kind = SHELF_FACT, .least = sizeof(press_fact), .entry = &fact_entry, .fold = shelf_fold_routed},
};

static const ev_selector press_selectors[] = {
    {.name = "desk.book", .offset = 0, .bytes = sizeof(press_book), .folds = press_folds, .fold_count = 2},
};
static const ev_selector early_selectors[] = {
    {.name = "board.book", .offset = 0, .bytes = sizeof(shelf_book), .folds = shelf_folds, .fold_count = 2},
};
static const ev_selector shelf_selectors[] = {
    {.name = "board.book", .offset = 0, .bytes = sizeof(shelf_book), .folds = shelf_folds, .fold_count = 4},
};

static const ev_module press_module = {.name = "desk.keeper", .handlers = press_handlers, .handler_count = 1,
                                       .selectors = press_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(press_book)};
static const ev_module early_module = {.name = "board.keeper", .selectors = early_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(shelf_book)};
static const ev_module shelf_module = {.name = "board.keeper", .handlers = shelf_handlers, .handler_count = 1,
                                       .selectors = shelf_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(shelf_book)};

static const ev_instance press_instance = {.module = &press_module, .state = &press_state,
                                           .state_bytes = sizeof(press_book)};
static const ev_instance early_instance = {.module = &early_module, .state = &shelf_state,
                                           .state_bytes = sizeof(shelf_book)};
static const ev_instance shelf_instance = {.module = &shelf_module, .state = &shelf_state,
                                           .state_bytes = sizeof(shelf_book)};

static const ev_subsystem press_subsystem = {.name = "desk", .catalog = &desk_catalog, .instances = &press_instance,
                                             .instance_count = 1};
static const ev_subsystem early_subsystem = {.name = "board", .catalog = &board_catalog, .instances = &early_instance,
                                             .instance_count = 1};
static const ev_subsystem shelf_subsystem = {.name = "board", .catalog = &board_catalog, .instances = &shelf_instance,
                                             .instance_count = 1};

static const ev_kind_ref press_inputs[] = {
    {.kind = PRESS_NOTE, .entry = &note_entry},
    {.kind = PRESS_FACT, .entry = &fact_entry},
};

static const ev_system press_system = {.name = "press", .subsystems = &press_subsystem, .subsystem_count = 1,
                                       .inputs = press_inputs, .input_count = 2, .step_bytes = PRESS_STEP_BYTES,
                                       .inbox_bytes = PRESS_INBOX_BYTES, .inbox_inputs = PRESS_INBOX_INPUTS};
static const ev_system early_system = {.name = "shelf", .subsystems = &early_subsystem, .subsystem_count = 1,
                                       .foreign = &early_foreign, .step_bytes = PRESS_STEP_BYTES};
static const ev_system shelf_system = {.name = "shelf", .subsystems = &shelf_subsystem, .subsystem_count = 1,
                                       .foreign = &shelf_foreign, .step_bytes = PRESS_STEP_BYTES};

static const ev_system *const early_systems[] = {&press_system, &early_system};
static const ev_system *const press_systems[] = {&press_system, &shelf_system};

static const ev_route plain_routes[] = {
    {.from = PRESS, .from_kind = PRESS_NOTE, .into = SHELF, .into_kind = SHELF_NOTE, .entry = &note_entry},
    {.from = PRESS, .from_kind = PRESS_FACT, .into = SHELF, .into_kind = SHELF_FACT, .entry = &fact_entry},
};
static const ev_route flagged_routes[] = {
    {.from = PRESS, .from_kind = PRESS_NOTE, .into = SHELF, .into_kind = SHELF_NOTE, .entry = &note_entry},
    {.from = PRESS, .from_kind = PRESS_FACT, .into = SHELF, .into_kind = SHELF_FACT, .entry = &fact_entry,
     .backfill = true},
};

const ev_application press_unrouted_application = {.name = "press", .systems = early_systems,
                                                   .system_count = PRESS_SYSTEMS, .routes = plain_routes,
                                                   .route_count = 1};
const ev_application press_routed_application = {.name = "press", .systems = press_systems,
                                                 .system_count = PRESS_SYSTEMS, .routes = plain_routes,
                                                 .route_count = 2};
const ev_application press_history_application = {.name = "press", .systems = press_systems,
                                                  .system_count = PRESS_SYSTEMS, .routes = flagged_routes,
                                                  .route_count = 2};

const press_book *press_book_now(void) {
    return &press_state;
}

const shelf_book *press_shelf_now(void) {
    return &shelf_state;
}

void press_books_clear(void) {
    memset(&press_state, 0, sizeof press_state);
    memset(&shelf_state, 0, sizeof shelf_state);
}
