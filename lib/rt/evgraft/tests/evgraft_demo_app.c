#include "lib/rt/evgraft/tests/evgraft_demo_app.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void emit_bytes(ev_out *out, uint16_t kind, const void *src, uint32_t len) {
    unsigned char *dst = ev_reserve(out, kind, len);
    if (dst == NULL) return;
    memcpy(dst, src, len);
    ev_commit(out);
}

void evgraft_demo_handle_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    graft_ask_ev ask;
    graft_waiting_ev wait;
    graft_add_ev add;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    wait.request = ask.request;
    emit_bytes(out, ev_view_kind(view, 1), &wait, sizeof wait);
    add.request = ask.request;
    add.amount = ask.amount;
    emit_bytes(out, ev_view_kind(view, 3), &add, sizeof add);
}

void evgraft_demo_handle_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    graft_add_ev add;
    graft_added_ev added;
    unsigned char *dst;
    (void)head;
    memcpy(&add, payload, sizeof add);
    added.request = add.request;
    added.total = add.amount + 10;
    dst = ev_reserve(out, ev_view_kind(view, 1), sizeof added);
    if (dst != NULL) {
        memcpy(dst, &added, sizeof added);
        ev_commit(out);
    }
}

void evgraft_demo_handle_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    graft_added_ev added;
    graft_answer_ev answer;
    unsigned char *dst;
    (void)head;
    memcpy(&added, payload, sizeof added);
    answer.request = added.request;
    answer.total = added.total;
    dst = ev_reserve(out, ev_view_kind(view, 2), sizeof answer);
    if (dst != NULL) {
        memcpy(dst, &answer, sizeof answer);
        ev_commit(out);
    }
}

void evgraft_demo_fold_ask(void *state, const ev_head *head, const unsigned char *payload) {
    graft_ask_ev ask;
    uint64_t val;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    memcpy(&val, state, sizeof val);
    val += ask.request;
    memcpy(state, &val, sizeof val);
}

void evgraft_demo_fold_added(void *state, const ev_head *head, const unsigned char *payload) {
    graft_added_ev added;
    int64_t val;
    (void)head;
    memcpy(&added, payload, sizeof added);
    memcpy(&val, (unsigned char *)state + 8, sizeof val);
    val += added.total;
    memcpy((unsigned char *)state + 8, &val, sizeof val);
}

void evgraft_demo_fold_roll(void *state, const ev_head *head, const unsigned char *payload) {
    graft_roll_ev roll;
    uint64_t count;
    (void)head;
    memcpy(&roll, payload, sizeof roll);
    memcpy(&count, state, sizeof count);
    count += roll.starts;
    memcpy(state, &count, sizeof count);
}

void evgraft_demo_fold_noop(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_field ASK_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_ask_ev, request), .count = 1},
    {.name = "amount", .scalar = EV_I64, .offset = offsetof(graft_ask_ev, amount), .count = 1},
};

static const ev_field WAIT_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_waiting_ev, request), .count = 1},
};

static const ev_field ANSWER_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_answer_ev, request), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(graft_answer_ev, total), .count = 1},
};

static const ev_field ADD_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_add_ev, request), .count = 1},
    {.name = "amount", .scalar = EV_I64, .offset = offsetof(graft_add_ev, amount), .count = 1},
};

static const ev_field ADDED_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_added_ev, request), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(graft_added_ev, total), .count = 1},
};

static const ev_field REFUSED_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(graft_refused_ev, request), .count = 1},
    {.name = "reason", .scalar = EV_U32, .offset = offsetof(graft_refused_ev, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(graft_refused_ev, reserved),
     .count = 1},
};

static const ev_field ROLL_FIELDS[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(graft_roll_ev, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(graft_roll_ev, system), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(graft_roll_ev, reserved),
     .count = 3},
};

static const ev_field EXTRA_FIELDS[] = {
    {.name = "mark", .scalar = EV_U64, .offset = offsetof(graft_extra_ev, mark), .count = 1},
};

const ev_entry evgraft_app_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(graft_ask_ev), .fields = ASK_FIELDS, .field_count = 2};

const ev_entry evgraft_app_waiting_entry = {.name = "desk.waiting", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                            .fixed_bytes = sizeof(graft_waiting_ev), .fields = WAIT_FIELDS,
                                            .field_count = 1};

const ev_entry evgraft_app_answer_entry = {.name = "desk.answer", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = sizeof(graft_answer_ev), .fields = ANSWER_FIELDS,
                                           .field_count = 2};

const ev_entry evgraft_app_roll_entry = {.name = "roll.present", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(graft_roll_ev), .fields = ROLL_FIELDS, .field_count = 3};

const ev_entry evgraft_app_add_entry = {.name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(graft_add_ev), .fields = ADD_FIELDS, .field_count = 2};

const ev_entry evgraft_app_added_entry = {.name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(graft_added_ev), .fields = ADDED_FIELDS,
                                          .field_count = 2};

const ev_entry evgraft_app_refused_entry = {.name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                            .fixed_bytes = sizeof(graft_refused_ev), .fields = REFUSED_FIELDS,
                                            .field_count = 3};

const ev_entry evgraft_app_extra_entry = {.name = "desk.extra", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                          .fixed_bytes = sizeof(graft_extra_ev), .fields = EXTRA_FIELDS,
                                          .field_count = 1};

static const ev_entry *const ROLL_ENTRIES[] = {&evgraft_app_roll_entry};
const ev_catalog evgraft_app_roll_lib = {.name = "roll", .scope = EV_SCOPE_LIBRARY, .entries = ROLL_ENTRIES,
                                         .entry_count = 1};
static const ev_catalog *const LISTED_ROLL[] = {&evgraft_app_roll_lib};

static const ev_entry *const DESK_ENTRIES[] = {&evgraft_app_ask_entry, &evgraft_app_waiting_entry,
                                               &evgraft_app_answer_entry, &evgraft_app_roll_entry};
const ev_catalog evgraft_app_desk_catalog = {.name = "kiosk.desk", .scope = 1, .entries = DESK_ENTRIES,
                                             .entry_count = 4, .libraries = LISTED_ROLL, .library_count = 1};

static const ev_entry *const FOREIGN_ENTRIES[] = {&evgraft_app_add_entry, &evgraft_app_added_entry,
                                                  &evgraft_app_refused_entry};
const ev_catalog evgraft_app_foreign_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                                .entries = FOREIGN_ENTRIES, .entry_count = 3};

static const ev_entry *const COUNTS_ENTRIES[] = {&evgraft_app_add_entry, &evgraft_app_added_entry,
                                                 &evgraft_app_refused_entry, &evgraft_app_roll_entry};
const ev_catalog evgraft_app_counts_catalog = {.name = "tally.counts", .scope = 1, .entries = COUNTS_ENTRIES,
                                               .entry_count = 4, .libraries = LISTED_ROLL, .library_count = 1};

static _Alignas(8) unsigned char kiosk_desk_state[GRAFT_DESK_STATE_BYTES];
static _Alignas(8) unsigned char kiosk_roll_state[GRAFT_ROLL_STATE_BYTES];
static _Alignas(8) unsigned char kiosk_book_state[GRAFT_BOOK_STATE_BYTES];
static _Alignas(8) unsigned char tally_counter_state[GRAFT_COUNTER_STATE_BYTES];
static _Alignas(8) unsigned char tally_roll_state[GRAFT_ROLL_STATE_BYTES];

const unsigned char evgraft_app_roll_initial[GRAFT_ROLL_STATE_BYTES] = {5, 0, 0, 0, 0, 0, 0, 0, 'k', 'i', 'o', 's',
                                                                        'k', 0, 0, 0};

static const ev_entry *const DESK_SLOTS[] = {&evgraft_app_ask_entry, &evgraft_app_waiting_entry,
                                             &evgraft_app_answer_entry, &evgraft_app_add_entry,
                                             &evgraft_app_added_entry, &evgraft_app_roll_entry,
                                             &evgraft_app_refused_entry};

static const ev_emit DESK_ASK_EMITS[] = {
    {.kind = GRAFT_SLOT_1, .most = 1, .entry = &evgraft_app_waiting_entry},
    {.kind = GRAFT_SLOT_3, .most = 1, .entry = &evgraft_app_add_entry},
};

static const ev_emit DESK_ADDED_EMITS[] = {
    {.kind = GRAFT_SLOT_2, .most = 1, .entry = &evgraft_app_answer_entry},
};

static const ev_handler DESK_HANDLERS[] = {
    {.kind = GRAFT_SLOT_0, .least = sizeof(graft_ask_ev), .entry = &evgraft_app_ask_entry,
     .handle = evgraft_demo_handle_ask, .emits = DESK_ASK_EMITS, .emit_count = 2},
    {.kind = GRAFT_SLOT_4, .least = sizeof(graft_added_ev), .entry = &evgraft_app_added_entry,
     .handle = evgraft_demo_handle_added, .emits = DESK_ADDED_EMITS, .emit_count = 1},
};

static const ev_fold DESK_FOLDS[] = {
    {.kind = GRAFT_SLOT_0, .least = sizeof(graft_ask_ev), .entry = &evgraft_app_ask_entry,
     .fold = evgraft_demo_fold_ask},
    {.kind = GRAFT_SLOT_1, .least = sizeof(graft_waiting_ev), .entry = &evgraft_app_waiting_entry,
     .fold = evgraft_demo_fold_noop},
    {.kind = GRAFT_SLOT_4, .least = sizeof(graft_added_ev), .entry = &evgraft_app_added_entry,
     .fold = evgraft_demo_fold_added},
    {.kind = GRAFT_SLOT_6, .least = sizeof(graft_refused_ev), .entry = &evgraft_app_refused_entry,
     .fold = evgraft_demo_fold_noop},
};

static const ev_selector DESK_SELECTORS[] = {
    {.name = "desk.book", .offset = 0, .bytes = GRAFT_DESK_STATE_BYTES, .folds = DESK_FOLDS, .fold_count = 4},
};

static const ev_read DESK_READS[] = {{.selector = "desk.book", .bytes = GRAFT_DESK_STATE_BYTES}};

static const ev_module DESK_MODULE = {.name = "desk.clerk", .handlers = DESK_HANDLERS, .handler_count = 2,
                                      .reads = DESK_READS, .read_count = 1, .selectors = DESK_SELECTORS,
                                      .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 7,
                                      .state_bytes = GRAFT_DESK_STATE_BYTES, .scratch_bytes = 64};

static const ev_entry *const ROLL_SLOTS[] = {&evgraft_app_roll_entry};
static const ev_fold ROLL_FOLDS[] = {
    {.kind = GRAFT_SLOT_0, .least = sizeof(graft_roll_ev), .entry = &evgraft_app_roll_entry,
     .fold = evgraft_demo_fold_roll},
};
static const ev_selector ROLL_SELECTORS[] = {
    {.name = "roll.label", .offset = 0, .bytes = GRAFT_ROLL_STATE_BYTES, .folds = ROLL_FOLDS, .fold_count = 1},
};
static const ev_module ROLL_MODULE = {.name = "roll.card", .selectors = ROLL_SELECTORS, .selector_count = 1,
                                      .slots = ROLL_SLOTS, .slot_count = 1, .state_bytes = GRAFT_ROLL_STATE_BYTES};

static const ev_fold BOOK_FOLDS[] = {
    {.kind = GRAFT_FOREIGN_ADDED, .least = sizeof(graft_added_ev), .entry = &evgraft_app_added_entry,
     .fold = evgraft_demo_fold_added},
};
static const ev_selector BOOK_SELECTORS[] = {
    {.name = "kiosk.totals", .offset = 0, .bytes = GRAFT_BOOK_STATE_BYTES, .folds = BOOK_FOLDS, .fold_count = 1},
};
static const ev_module BOOK_MODULE = {.name = "kiosk.totals", .selectors = BOOK_SELECTORS, .selector_count = 1,
                                      .state_bytes = GRAFT_BOOK_STATE_BYTES};

static const ev_bind KIOSK_ROLL_BINDS[] = {{.slot = 0, .kind = GRAFT_DESK_ROLL}};

static const ev_instance KIOSK_INSTANCES[] = {
    {.module = &DESK_MODULE, .state = kiosk_desk_state, .state_bytes = GRAFT_DESK_STATE_BYTES},
    {.module = &ROLL_MODULE, .state = kiosk_roll_state, .initial = evgraft_app_roll_initial,
     .state_bytes = GRAFT_ROLL_STATE_BYTES, .binds = KIOSK_ROLL_BINDS, .bind_count = 1},
};

static const ev_instance KIOSK_SHARED[] = {
    {.module = &BOOK_MODULE, .state = kiosk_book_state, .state_bytes = GRAFT_BOOK_STATE_BYTES},
};

static const ev_subsystem KIOSK_SUBS[] = {
    {.name = "desk", .catalog = &evgraft_app_desk_catalog, .instances = KIOSK_INSTANCES, .instance_count = 2},
};

static const ev_kind_ref KIOSK_INPUTS[] = {{.kind = GRAFT_DESK_ASK, .entry = &evgraft_app_ask_entry}};
static const ev_kind_ref KIOSK_OUTLETS[] = {{.kind = GRAFT_DESK_ANSWER, .entry = &evgraft_app_answer_entry}};

const ev_system evgraft_app_kiosk = {.name = "kiosk", .subsystems = KIOSK_SUBS, .subsystem_count = 1,
                                     .foreign = &evgraft_app_foreign_catalog, .shared = KIOSK_SHARED, .shared_count = 1,
                                     .inputs = KIOSK_INPUTS, .input_count = 1, .outlets = KIOSK_OUTLETS,
                                     .outlet_count = 1, .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_entry *const COUNTER_SLOTS[] = {&evgraft_app_add_entry, &evgraft_app_added_entry,
                                                &evgraft_app_refused_entry};
static const ev_emit COUNTER_EMITS[] = {
    {.kind = GRAFT_SLOT_1, .most = 1, .entry = &evgraft_app_added_entry},
    {.kind = GRAFT_SLOT_2, .most = 1, .entry = &evgraft_app_refused_entry},
};
static const ev_handler COUNTER_HANDLERS[] = {
    {.kind = GRAFT_SLOT_0, .least = sizeof(graft_add_ev), .entry = &evgraft_app_add_entry,
     .handle = evgraft_demo_handle_add, .emits = COUNTER_EMITS, .emit_count = 2},
};
static const ev_fold COUNTER_FOLDS[] = {
    {.kind = GRAFT_SLOT_1, .least = sizeof(graft_added_ev), .entry = &evgraft_app_added_entry,
     .fold = evgraft_demo_fold_added},
};
static const ev_selector COUNTER_SELECTORS[] = {
    {.name = "counts.state", .offset = 0, .bytes = GRAFT_COUNTER_STATE_BYTES, .folds = COUNTER_FOLDS, .fold_count = 1},
};
static const ev_module COUNTER_MODULE = {.name = "counts.counter", .handlers = COUNTER_HANDLERS, .handler_count = 1,
                                         .selectors = COUNTER_SELECTORS, .selector_count = 1, .slots = COUNTER_SLOTS,
                                         .slot_count = 3, .state_bytes = GRAFT_COUNTER_STATE_BYTES,
                                         .scratch_bytes = 64};

static const ev_instance TALLY_INSTANCES[] = {
    {.module = &COUNTER_MODULE, .state = tally_counter_state, .state_bytes = GRAFT_COUNTER_STATE_BYTES},
    {.module = &ROLL_MODULE, .state = tally_roll_state, .initial = evgraft_app_roll_initial,
     .state_bytes = GRAFT_ROLL_STATE_BYTES},
};

static const ev_subsystem TALLY_SUBS[] = {
    {.name = "counts", .catalog = &evgraft_app_counts_catalog, .instances = TALLY_INSTANCES, .instance_count = 2},
};

const ev_system evgraft_app_tally = {.name = "tally", .subsystems = TALLY_SUBS, .subsystem_count = 1,
                                     .step_bytes = 1024};

const ev_system *const evgraft_app_systems[2] = {&evgraft_app_kiosk, &evgraft_app_tally};

const ev_route evgraft_app_routes[3] = {
    {GRAFT_KIOSK_INDEX, GRAFT_FOREIGN_ADD, GRAFT_TALLY_INDEX, GRAFT_COUNTS_ADD, &evgraft_app_add_entry, false},
    {GRAFT_TALLY_INDEX, GRAFT_COUNTS_ADDED, GRAFT_KIOSK_INDEX, GRAFT_FOREIGN_ADDED, &evgraft_app_added_entry, false},
    {GRAFT_TALLY_INDEX, GRAFT_COUNTS_REFUSED, GRAFT_KIOSK_INDEX, GRAFT_FOREIGN_REFUSED, &evgraft_app_refused_entry,
     false},
};

const ev_application evgraft_app_demo = {.name = "demo", .systems = evgraft_app_systems, .system_count = 2,
                                         .routes = evgraft_app_routes, .route_count = 3};
