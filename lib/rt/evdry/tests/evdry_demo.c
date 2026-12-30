#include "lib/rt/evdry/tests/evdry_demo.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void emit_copy(ev_out *out, uint16_t kind, const void *src, uint32_t len) {
    unsigned char *dst = ev_reserve(out, kind, len);
    if (dst == NULL) return;
    memcpy(dst, src, len);
    ev_commit(out);
}

void evdry_demo_handle_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_ask ask;
    evdry_demo_waiting wait;
    evdry_demo_add add;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    wait.request = ask.request;
    emit_copy(out, ev_view_kind(view, 1), &wait, sizeof wait);
    add.request = ask.request;
    add.amount = ask.amount + (book == NULL ? 0 : (int64_t)book->requests);
    emit_copy(out, ev_view_kind(view, 3), &add, sizeof add);
}

void evdry_demo_handle_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_added added;
    evdry_demo_answer answer;
    (void)head;
    memcpy(&added, payload, sizeof added);
    answer.request = added.request;
    answer.total = added.total + (book == NULL ? 0 : book->total);
    emit_copy(out, ev_view_kind(view, 2), &answer, sizeof answer);
}

void evdry_demo_fold_ask(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_state *book = state;
    evdry_demo_ask ask;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    book->requests += ask.request;
}

void evdry_demo_fold_waiting(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_state *book = state;
    evdry_demo_waiting wait;
    (void)head;
    memcpy(&wait, payload, sizeof wait);
    book->total += (int64_t)wait.request;
}

void evdry_demo_fold_added(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_state *book = state;
    evdry_demo_added added;
    (void)head;
    memcpy(&added, payload, sizeof added);
    book->total += added.total;
}

void evdry_demo_fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_state *book = state;
    evdry_demo_refused refused;
    (void)head;
    memcpy(&refused, payload, sizeof refused);
    book->total += (int64_t)refused.reason;
}

void evdry_demo_fold_roll(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_roll roll;
    uint64_t count;
    (void)head;
    memcpy(&roll, payload, sizeof roll);
    memcpy(&count, state, sizeof count);
    count += roll.starts;
    memcpy(state, &count, sizeof count);
}

static const ev_field ASK_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(evdry_demo_ask, request), .count = 1},
    {.name = "amount", .scalar = EV_I64, .offset = offsetof(evdry_demo_ask, amount), .count = 1},
};

static const ev_field WAIT_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(evdry_demo_waiting, request), .count = 1},
};

static const ev_field ANSWER_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(evdry_demo_answer, request), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(evdry_demo_answer, total), .count = 1},
};

static const ev_field ADD_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(evdry_demo_add, request), .count = 1},
    {.name = "amount", .scalar = EV_I64, .offset = offsetof(evdry_demo_add, amount), .count = 1},
};

static const ev_field ADDED_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(evdry_demo_added, request), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(evdry_demo_added, total), .count = 1},
};

static const ev_field REFUSED_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(evdry_demo_refused, request), .count = 1},
    {.name = "reason", .scalar = EV_U32, .offset = offsetof(evdry_demo_refused, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(evdry_demo_refused, reserved),
     .count = 1},
};

static const ev_field ROLL_FIELDS[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(evdry_demo_roll, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(evdry_demo_roll, system), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(evdry_demo_roll, reserved),
     .count = 3},
};

const ev_entry evdry_demo_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(evdry_demo_ask), .fields = ASK_FIELDS, .field_count = 2};

const ev_entry evdry_demo_waiting_entry = {.name = "desk.waiting", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = sizeof(evdry_demo_waiting), .fields = WAIT_FIELDS,
                                           .field_count = 1};

const ev_entry evdry_demo_answer_entry = {.name = "desk.answer", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(evdry_demo_answer), .fields = ANSWER_FIELDS,
                                          .field_count = 2};

const ev_entry evdry_demo_roll_entry = {.name = "roll.present", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(evdry_demo_roll), .fields = ROLL_FIELDS,
                                        .field_count = 3};

const ev_entry evdry_demo_add_entry = {.name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(evdry_demo_add), .fields = ADD_FIELDS, .field_count = 2};

const ev_entry evdry_demo_added_entry = {.name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(evdry_demo_added), .fields = ADDED_FIELDS,
                                         .field_count = 2};

const ev_entry evdry_demo_refused_entry = {.name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = sizeof(evdry_demo_refused), .fields = REFUSED_FIELDS,
                                           .field_count = 3};

static const ev_entry *const ROLL_ENTRIES[] = {&evdry_demo_roll_entry};
static const ev_catalog ROLL_LIB = {.name = "roll", .scope = EV_SCOPE_LIBRARY, .entries = ROLL_ENTRIES,
                                    .entry_count = 1};
static const ev_catalog *const LISTED_ROLL[] = {&ROLL_LIB};

static const ev_entry *const DESK_ENTRIES[] = {&evdry_demo_ask_entry, &evdry_demo_waiting_entry,
                                               &evdry_demo_answer_entry, &evdry_demo_roll_entry};
static const ev_catalog DESK_CATALOG = {.name = "kiosk.desk", .scope = 1, .entries = DESK_ENTRIES, .entry_count = 4,
                                        .libraries = LISTED_ROLL, .library_count = 1};

static const ev_entry *const FOREIGN_ENTRIES[] = {&evdry_demo_add_entry, &evdry_demo_added_entry,
                                                  &evdry_demo_refused_entry};
static const ev_catalog FOREIGN_CATALOG = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                           .entries = FOREIGN_ENTRIES, .entry_count = 3};

const unsigned char evdry_demo_roll_initial[EVDRY_DEMO_ROLL_BYTES] = {5, 0, 0, 0, 0, 0, 0, 0,
                                                                      'k', 'i', 'o', 's', 'k', 0, 0, 0};

static const ev_entry *const DESK_SLOTS[] = {&evdry_demo_ask_entry, &evdry_demo_waiting_entry,
                                             &evdry_demo_answer_entry, &evdry_demo_add_entry,
                                             &evdry_demo_added_entry, &evdry_demo_roll_entry,
                                             &evdry_demo_refused_entry};

static const ev_emit DESK_ASK_EMITS[] = {
    {.kind = EVDRY_DEMO_SLOT_1, .most = 1, .entry = &evdry_demo_waiting_entry},
    {.kind = EVDRY_DEMO_SLOT_3, .most = 1, .entry = &evdry_demo_add_entry},
};

static const ev_emit DESK_ADDED_EMITS[] = {
    {.kind = EVDRY_DEMO_SLOT_2, .most = 1, .entry = &evdry_demo_answer_entry},
};

static const ev_handler DESK_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = evdry_demo_handle_ask, .emits = DESK_ASK_EMITS, .emit_count = 2},
    {.kind = EVDRY_DEMO_SLOT_4, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .handle = evdry_demo_handle_added, .emits = DESK_ADDED_EMITS, .emit_count = 1},
};

static const ev_fold DESK_FOLDS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .fold = evdry_demo_fold_ask},
    {.kind = EVDRY_DEMO_SLOT_1, .least = sizeof(evdry_demo_waiting), .entry = &evdry_demo_waiting_entry,
     .fold = evdry_demo_fold_waiting},
    {.kind = EVDRY_DEMO_SLOT_4, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .fold = evdry_demo_fold_added},
    {.kind = EVDRY_DEMO_SLOT_6, .least = sizeof(evdry_demo_refused), .entry = &evdry_demo_refused_entry,
     .fold = evdry_demo_fold_refused},
};

static const ev_selector DESK_SELECTORS[] = {
    {.name = "desk.book", .offset = 0, .bytes = EVDRY_DEMO_STATE_BYTES, .folds = DESK_FOLDS, .fold_count = 4},
};

static const ev_read DESK_READS[] = {{.selector = "desk.book", .bytes = EVDRY_DEMO_STATE_BYTES}};

static const ev_module DESK_MODULE = {.name = "desk.clerk", .handlers = DESK_HANDLERS,
                                      .handler_count = EVDRY_DEMO_HANDLER_COUNT, .reads = DESK_READS,
                                      .read_count = 1, .selectors = DESK_SELECTORS, .selector_count = 1,
                                      .slots = DESK_SLOTS, .slot_count = 7, .state_bytes = EVDRY_DEMO_STATE_BYTES,
                                      .scratch_bytes = 64};

static const ev_entry *const ROLL_SLOTS[] = {&evdry_demo_roll_entry};
static const ev_fold ROLL_FOLDS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_roll), .entry = &evdry_demo_roll_entry,
     .fold = evdry_demo_fold_roll},
};
static const ev_selector ROLL_SELECTORS[] = {
    {.name = "roll.label", .offset = 0, .bytes = EVDRY_DEMO_ROLL_BYTES, .folds = ROLL_FOLDS, .fold_count = 1},
};
static const ev_module ROLL_MODULE = {.name = "roll.card", .selectors = ROLL_SELECTORS, .selector_count = 1,
                                      .slots = ROLL_SLOTS, .slot_count = 1, .state_bytes = EVDRY_DEMO_ROLL_BYTES};

static const ev_fold TOTALS_FOLDS[] = {
    {.kind = EVDRY_DEMO_FOREIGN_ADDED, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .fold = evdry_demo_fold_added},
};
static const ev_selector TOTALS_SELECTORS[] = {
    {.name = "kiosk.totals", .offset = 0, .bytes = EVDRY_DEMO_TOTALS_BYTES, .folds = TOTALS_FOLDS, .fold_count = 1},
};
static const ev_module TOTALS_MODULE = {.name = "kiosk.totals", .selectors = TOTALS_SELECTORS, .selector_count = 1,
                                        .state_bytes = EVDRY_DEMO_TOTALS_BYTES};

static const ev_bind ROLL_BINDS[] = {{.slot = 0, .kind = EVDRY_DEMO_DESK_ROLL}};

static const ev_instance KIOSK_INSTANCES[] = {
    {.module = &DESK_MODULE, .state = NULL, .state_bytes = EVDRY_DEMO_STATE_BYTES},
    {.module = &ROLL_MODULE, .state = NULL, .initial = evdry_demo_roll_initial, .state_bytes = EVDRY_DEMO_ROLL_BYTES,
     .binds = ROLL_BINDS, .bind_count = 1},
};

static const ev_instance KIOSK_SHARED[] = {
    {.module = &TOTALS_MODULE, .state = NULL, .state_bytes = EVDRY_DEMO_TOTALS_BYTES},
};

static const ev_subsystem KIOSK_SUBS[] = {
    {.name = "desk", .catalog = &DESK_CATALOG, .instances = KIOSK_INSTANCES, .instance_count = 2},
};

static const ev_kind_ref KIOSK_INPUTS[] = {{.kind = EVDRY_DEMO_DESK_ASK, .entry = &evdry_demo_ask_entry}};
static const ev_kind_ref KIOSK_OUTLETS[] = {{.kind = EVDRY_DEMO_DESK_ANSWER, .entry = &evdry_demo_answer_entry}};

const ev_system evdry_demo_kiosk = {.name = "kiosk", .subsystems = KIOSK_SUBS, .subsystem_count = 1,
                                    .foreign = &FOREIGN_CATALOG, .shared = KIOSK_SHARED, .shared_count = 1,
                                    .inputs = KIOSK_INPUTS, .input_count = 1, .outlets = KIOSK_OUTLETS,
                                    .outlet_count = 1, .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_catalog TALLY_CATALOG = {.name = "tally.counts", .scope = 1, .entries = FOREIGN_ENTRIES,
                                         .entry_count = 3};
static const ev_subsystem TALLY_SUBS[] = {{.name = "counts", .catalog = &TALLY_CATALOG}};

const ev_system evdry_demo_tally = {.name = "tally", .subsystems = TALLY_SUBS, .subsystem_count = 1,
                                    .step_bytes = 1024};

const ev_system *const evdry_demo_apps[2] = {&evdry_demo_kiosk, &evdry_demo_tally};
