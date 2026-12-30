#include "lib/rt/evdry/tests/evdry_demo.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void emit_one(ev_out *out, uint16_t kind, const void *src, uint32_t len) {
    unsigned char *dst = ev_reserve(out, kind, len);
    if (dst == NULL) return;
    memcpy(dst, src, len);
    ev_commit(out);
}

static void handle_wrong_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_ask ask;
    evdry_demo_waiting wait;
    evdry_demo_add add;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    wait.request = ask.request == 2 ? ask.request + 10u : ask.request;
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
    add.request = ask.request;
    add.amount = ask.amount + (book == NULL ? 0 : (int64_t)book->requests);
    emit_one(out, ev_view_kind(view, 3), &add, sizeof add);
}

static void handle_v2_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_v2_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_ask ask;
    evdry_demo_waiting wait;
    evdry_demo_add add;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    wait.request = ask.request;
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
    add.request = ask.request;
    add.amount = ask.amount + (book == NULL ? 0 : (int64_t)book->requests);
    emit_one(out, ev_view_kind(view, 3), &add, sizeof add);
}

static void handle_v2_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_v2_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_added added;
    evdry_demo_answer answer;
    (void)head;
    memcpy(&added, payload, sizeof added);
    answer.request = added.request;
    answer.total = added.total + (book == NULL ? 0 : book->total);
    emit_one(out, ev_view_kind(view, 2), &answer, sizeof answer);
}

static void fold_v2_ask(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_v2_state *book = state;
    evdry_demo_ask ask;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    book->requests += ask.request;
    book->ask_count += 1u;
}

static void fold_v2_waiting(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_v2_state *book = state;
    evdry_demo_waiting wait;
    (void)head;
    memcpy(&wait, payload, sizeof wait);
    book->total += (int64_t)wait.request;
}

static void fold_v2_added(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_v2_state *book = state;
    evdry_demo_added added;
    (void)head;
    memcpy(&added, payload, sizeof added);
    book->total += added.total;
}

static void fold_v2_refused(void *state, const ev_head *head, const unsigned char *payload) {
    evdry_demo_v2_state *book = state;
    evdry_demo_refused refused;
    (void)head;
    memcpy(&refused, payload, sizeof refused);
    book->total += (int64_t)refused.reason;
}

static void handle_refuse_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evdry_demo_waiting wait = {.request = 1};
    (void)head;
    (void)payload;
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
}

static void handle_cheat_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_state *mutable_book;
    evdry_demo_waiting wait = {.request = 9};
    (void)head;
    (void)payload;
    if (book != NULL) {
        memcpy(&mutable_book, &book, sizeof mutable_book);
        mutable_book->requests = 0xDEADBEEFull;
    }
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
}

static void handle_solo_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evdry_demo_state *book = ev_view_state(view, 0, sizeof *book);
    evdry_demo_ask ask;
    evdry_demo_waiting wait;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    wait.request = ask.request + (book == NULL ? 0 : book->requests);
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
}

static void handle_bidi_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evdry_demo_ask ask;
    evdry_demo_added added;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    added.request = ask.request;
    added.total = ask.amount;
    emit_one(out, ev_view_kind(view, 3), &added, sizeof added);
}

static void handle_bidi_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evdry_demo_added added;
    evdry_demo_waiting wait;
    (void)head;
    memcpy(&added, payload, sizeof added);
    wait.request = added.request;
    emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
}

static void handle_big_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evdry_demo_ask ask;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    for (uint64_t idx = 0; idx < EVDRY_DEMO_BIG_MOST; idx++) {
        evdry_demo_waiting wait = {.request = ask.request + idx};
        emit_one(out, ev_view_kind(view, 1), &wait, sizeof wait);
    }
}

static const ev_entry *const DESK_ENTRIES[] = {&evdry_demo_ask_entry, &evdry_demo_waiting_entry,
                                               &evdry_demo_answer_entry};
static const ev_catalog DESK_CATALOG = {.name = "kiosk.desk", .scope = 1, .entries = DESK_ENTRIES, .entry_count = 3};
static const ev_entry *const FOREIGN_ENTRIES[] = {&evdry_demo_add_entry, &evdry_demo_added_entry,
                                                  &evdry_demo_refused_entry};
static const ev_catalog FOREIGN_CATALOG = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                           .entries = FOREIGN_ENTRIES, .entry_count = 3};
static const ev_entry *const DESK_SLOTS[] = {&evdry_demo_ask_entry, &evdry_demo_waiting_entry,
                                             &evdry_demo_answer_entry, &evdry_demo_add_entry,
                                             &evdry_demo_added_entry, &evdry_demo_refused_entry};
static const ev_emit ASK_EMITS[] = {
    {.kind = EVDRY_DEMO_SLOT_1, .most = 1, .entry = &evdry_demo_waiting_entry},
    {.kind = EVDRY_DEMO_SLOT_3, .most = 1, .entry = &evdry_demo_add_entry},
};
static const ev_emit ADDED_EMITS[] = {
    {.kind = EVDRY_DEMO_SLOT_2, .most = 1, .entry = &evdry_demo_answer_entry},
};
static const ev_fold DESK_FOLDS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .fold = evdry_demo_fold_ask},
    {.kind = EVDRY_DEMO_SLOT_1, .least = sizeof(evdry_demo_waiting), .entry = &evdry_demo_waiting_entry,
     .fold = evdry_demo_fold_waiting},
    {.kind = EVDRY_DEMO_SLOT_4, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .fold = evdry_demo_fold_added},
    {.kind = EVDRY_DEMO_SLOT_5, .least = sizeof(evdry_demo_refused), .entry = &evdry_demo_refused_entry,
     .fold = evdry_demo_fold_refused},
};
static const ev_selector DESK_SELECTORS[] = {
    {.name = "desk.book", .offset = 0, .bytes = EVDRY_DEMO_STATE_BYTES, .folds = DESK_FOLDS, .fold_count = 4},
};
static const ev_read DESK_READS[] = {{.selector = "desk.book", .bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_kind_ref KIOSK_INPUTS[] = {{.kind = EVDRY_DEMO_DESK_ASK, .entry = &evdry_demo_ask_entry}};
static const ev_kind_ref KIOSK_OUTLETS[] = {{.kind = EVDRY_DEMO_DESK_ANSWER, .entry = &evdry_demo_answer_entry}};

static const ev_handler WRONG_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_wrong_ask, .emits = ASK_EMITS, .emit_count = 2},
    {.kind = EVDRY_DEMO_SLOT_4, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .handle = evdry_demo_handle_added, .emits = ADDED_EMITS, .emit_count = 1},
};
static const ev_module WRONG_MODULE = {.name = "desk.clerk", .handlers = WRONG_HANDLERS, .handler_count = 2,
                                       .reads = DESK_READS, .read_count = 1, .selectors = DESK_SELECTORS,
                                       .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 6,
                                       .state_bytes = EVDRY_DEMO_STATE_BYTES, .scratch_bytes = 64};
static const ev_instance WRONG_INST[] = {{.module = &WRONG_MODULE, .state_bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_subsystem WRONG_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = WRONG_INST,
                                           .instance_count = 1}};
const ev_system evdry_wrong_kiosk = {.name = "kiosk", .subsystems = WRONG_SUBS, .subsystem_count = 1,
                                     .foreign = &FOREIGN_CATALOG, .inputs = KIOSK_INPUTS, .input_count = 1,
                                     .outlets = KIOSK_OUTLETS, .outlet_count = 1, .step_bytes = 1024,
                                     .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_handler V2_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_v2_ask, .emits = ASK_EMITS, .emit_count = 2},
    {.kind = EVDRY_DEMO_SLOT_4, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .handle = handle_v2_added, .emits = ADDED_EMITS, .emit_count = 1},
};
static const ev_fold V2_FOLDS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .fold = fold_v2_ask},
    {.kind = EVDRY_DEMO_SLOT_1, .least = sizeof(evdry_demo_waiting), .entry = &evdry_demo_waiting_entry,
     .fold = fold_v2_waiting},
    {.kind = EVDRY_DEMO_SLOT_4, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .fold = fold_v2_added},
    {.kind = EVDRY_DEMO_SLOT_5, .least = sizeof(evdry_demo_refused), .entry = &evdry_demo_refused_entry,
     .fold = fold_v2_refused},
};
static const ev_selector V2_SELECTORS[] = {
    {.name = "desk.book", .offset = 0, .bytes = EVDRY_DEMO_V2_STATE_BYTES, .folds = V2_FOLDS, .fold_count = 4},
};
static const ev_read V2_READS[] = {{.selector = "desk.book", .bytes = EVDRY_DEMO_V2_STATE_BYTES}};
static const ev_module V2_MODULE = {.name = "desk.clerk", .handlers = V2_HANDLERS, .handler_count = 2,
                                    .reads = V2_READS, .read_count = 1, .selectors = V2_SELECTORS,
                                    .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 6,
                                    .state_bytes = EVDRY_DEMO_V2_STATE_BYTES, .scratch_bytes = 64};
static const ev_instance V2_INST[] = {{.module = &V2_MODULE, .state_bytes = EVDRY_DEMO_V2_STATE_BYTES}};
static const ev_subsystem V2_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = V2_INST,
                                        .instance_count = 1}};
const ev_system evdry_v2_kiosk = {.name = "kiosk", .subsystems = V2_SUBS, .subsystem_count = 1,
                                  .foreign = &FOREIGN_CATALOG, .inputs = KIOSK_INPUTS, .input_count = 1,
                                  .outlets = KIOSK_OUTLETS, .outlet_count = 1, .step_bytes = 1024,
                                  .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_emit WAIT_ONE_EMIT[] = {{.kind = EVDRY_DEMO_SLOT_1, .most = 1, .entry = &evdry_demo_waiting_entry}};
static const ev_emit WAIT_BIG_EMIT[] = {
    {.kind = EVDRY_DEMO_SLOT_1, .most = EVDRY_DEMO_BIG_MOST, .entry = &evdry_demo_waiting_entry},
};
static const ev_handler REFUSE_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_refuse_ask, .emits = WAIT_ONE_EMIT, .emit_count = 1},
};
static const ev_fold SOLO_FOLDS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .fold = evdry_demo_fold_ask},
    {.kind = EVDRY_DEMO_SLOT_1, .least = sizeof(evdry_demo_waiting), .entry = &evdry_demo_waiting_entry,
     .fold = evdry_demo_fold_waiting},
};
static const ev_selector SOLO_SELECTORS[] = {
    {.name = "desk.book", .offset = 0, .bytes = EVDRY_DEMO_STATE_BYTES, .folds = SOLO_FOLDS, .fold_count = 2},
};
static const ev_module REFUSE_MODULE = {.name = "desk.clerk", .handlers = REFUSE_HANDLERS, .handler_count = 1,
                                        .reads = DESK_READS, .read_count = 1, .selectors = SOLO_SELECTORS,
                                        .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 3,
                                        .state_bytes = EVDRY_DEMO_STATE_BYTES, .scratch_bytes = 64};
static const ev_instance REFUSE_INST[] = {{.module = &REFUSE_MODULE, .state_bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_subsystem REFUSE_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = REFUSE_INST,
                                            .instance_count = 1}};
const ev_system evdry_refuse_kiosk = {.name = "kiosk", .subsystems = REFUSE_SUBS, .subsystem_count = 1,
                                      .inputs = KIOSK_INPUTS, .input_count = 1, .step_bytes = 1024,
                                      .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_handler CHEAT_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_cheat_ask, .emits = WAIT_ONE_EMIT, .emit_count = 1},
};
static const ev_module CHEAT_MODULE = {.name = "desk.clerk", .handlers = CHEAT_HANDLERS, .handler_count = 1,
                                       .reads = DESK_READS, .read_count = 1, .selectors = SOLO_SELECTORS,
                                       .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 3,
                                       .state_bytes = EVDRY_DEMO_STATE_BYTES, .scratch_bytes = 64};
static const ev_instance CHEAT_INST[] = {{.module = &CHEAT_MODULE, .state_bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_subsystem CHEAT_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = CHEAT_INST,
                                           .instance_count = 1}};
const ev_system evdry_cheat_kiosk = {.name = "kiosk", .subsystems = CHEAT_SUBS, .subsystem_count = 1,
                                     .inputs = KIOSK_INPUTS, .input_count = 1, .step_bytes = 1024,
                                     .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_handler SOLO_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_solo_ask, .emits = WAIT_ONE_EMIT, .emit_count = 1},
};
static const ev_module SOLO_MODULE = {.name = "desk.clerk", .handlers = SOLO_HANDLERS, .handler_count = 1,
                                      .reads = DESK_READS, .read_count = 1, .selectors = SOLO_SELECTORS,
                                      .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 3,
                                      .state_bytes = EVDRY_DEMO_STATE_BYTES, .scratch_bytes = 64};
static const ev_instance SOLO_INST[] = {{.module = &SOLO_MODULE, .state_bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_subsystem SOLO_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = SOLO_INST,
                                          .instance_count = 1}};
const ev_system evdry_solo_kiosk = {.name = "kiosk", .subsystems = SOLO_SUBS, .subsystem_count = 1,
                                    .inputs = KIOSK_INPUTS, .input_count = 1, .step_bytes = 1024,
                                    .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_emit BIDI_ASK_EMITS[] = {{.kind = EVDRY_DEMO_SLOT_3, .most = 1, .entry = &evdry_demo_added_entry}};
static const ev_emit BIDI_ADDED_EMITS[] = {{.kind = EVDRY_DEMO_SLOT_1, .most = 1, .entry = &evdry_demo_waiting_entry}};
static const ev_handler BIDI_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_bidi_ask, .emits = BIDI_ASK_EMITS, .emit_count = 1},
    {.kind = EVDRY_DEMO_SLOT_3, .least = sizeof(evdry_demo_added), .entry = &evdry_demo_added_entry,
     .handle = handle_bidi_added, .emits = BIDI_ADDED_EMITS, .emit_count = 1},
};
static const ev_entry *const BIDI_FOREIGN_ENTRIES[] = {&evdry_demo_added_entry};
static const ev_catalog BIDI_FOREIGN = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                        .entries = BIDI_FOREIGN_ENTRIES, .entry_count = 1};
static const ev_entry *const BIDI_SLOTS[] = {&evdry_demo_ask_entry, &evdry_demo_waiting_entry,
                                             &evdry_demo_answer_entry, &evdry_demo_added_entry};
static const ev_module BIDI_MODULE = {.name = "desk.clerk", .handlers = BIDI_HANDLERS, .handler_count = 2,
                                      .selectors = SOLO_SELECTORS, .selector_count = 1,
                                      .slots = BIDI_SLOTS, .slot_count = 4, .state_bytes = EVDRY_DEMO_STATE_BYTES};
static const ev_instance BIDI_INST[] = {{.module = &BIDI_MODULE, .state_bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_subsystem BIDI_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = BIDI_INST,
                                          .instance_count = 1}};
const ev_system evdry_bidi_kiosk = {.name = "kiosk", .subsystems = BIDI_SUBS, .subsystem_count = 1,
                                    .foreign = &BIDI_FOREIGN, .inputs = KIOSK_INPUTS, .input_count = 1,
                                    .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 32};

static const ev_handler BIG_HANDLERS[] = {
    {.kind = EVDRY_DEMO_SLOT_0, .least = sizeof(evdry_demo_ask), .entry = &evdry_demo_ask_entry,
     .handle = handle_big_ask, .emits = WAIT_BIG_EMIT, .emit_count = 1},
};
static const ev_module BIG_MODULE = {.name = "desk.clerk", .handlers = BIG_HANDLERS, .handler_count = 1,
                                     .reads = DESK_READS, .read_count = 1, .selectors = SOLO_SELECTORS,
                                     .selector_count = 1, .slots = DESK_SLOTS, .slot_count = 3,
                                     .state_bytes = EVDRY_DEMO_STATE_BYTES, .scratch_bytes = 64};
static const ev_instance BIG_INST[] = {{.module = &BIG_MODULE, .state_bytes = EVDRY_DEMO_STATE_BYTES}};
static const ev_subsystem BIG_SUBS[] = {{.name = "desk", .catalog = &DESK_CATALOG, .instances = BIG_INST,
                                         .instance_count = 1}};
const ev_system evdry_big_kiosk = {.name = "kiosk", .subsystems = BIG_SUBS, .subsystem_count = 1,
                                   .inputs = KIOSK_INPUTS, .input_count = 1, .step_bytes = EVDRY_DEMO_BIG_STEP,
                                   .inbox_bytes = 4096, .inbox_inputs = 32};
