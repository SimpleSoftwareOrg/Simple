#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

enum {
    SHOP = 0,
    TILL = 1,
    SHOP_ASK = EV_SCOPE_KINDS,
    SHOP_ANSWER,
    SHOP_NOTE,
    SHOP_PAY = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    TILL_PAY = EV_SCOPE_KINDS,
    TILL_NOTE,
    PLACE_STATE = 24
};

typedef struct place_sum {
    uint64_t request;
    int64_t amount;
} place_sum;

static const ev_field SUM_FIELDS[] = {
    {.name = "request", .scalar = EV_U64, .offset = offsetof(place_sum, request), .count = 1},
    {.name = "amount", .scalar = EV_I64, .offset = offsetof(place_sum, amount), .count = 1},
};

static const ev_entry ASK = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(place_sum),
                             .fields = SUM_FIELDS, .field_count = 2};
static const ev_entry ANSWER = {.name = "desk.answer", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(place_sum),
                                .fields = SUM_FIELDS, .field_count = 2};
static const ev_entry PAY = {.name = "drawer.pay", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(place_sum),
                             .fields = SUM_FIELDS, .field_count = 2};
static const ev_entry NOTE = {.name = "mark.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(place_sum),
                              .fields = SUM_FIELDS, .field_count = 2};

static void put_sum(ev_out *out, uint16_t kind, const place_sum *sum) {
    unsigned char *place = ev_reserve(out, kind, sizeof *sum);
    if (place == NULL) return;
    memcpy(place, sum, sizeof *sum);
    ev_commit(out);
}

static void pass_on(const unsigned char *payload, ev_out *out, uint16_t kind) {
    place_sum sum;
    memcpy(&sum, payload, sizeof sum);
    put_sum(out, kind, &sum);
}

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    pass_on(payload, out, SHOP_PAY);
}

static void on_note(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const unsigned char *book = ev_view_state(view, 0, sizeof(int64_t));
    place_sum sum;
    (void)head;
    memcpy(&sum, payload, sizeof sum);
    if (book != NULL) memcpy(&sum.amount, book, sizeof sum.amount);
    put_sum(out, SHOP_ANSWER, &sum);
}

static void on_pay(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    pass_on(payload, out, TILL_NOTE);
}

static void add_amount(void *state, const ev_head *head, const unsigned char *payload) {
    place_sum sum;
    int64_t total;
    (void)head;
    memcpy(&sum, payload, sizeof sum);
    memcpy(&total, state, sizeof total);
    total += sum.amount;
    memcpy(state, &total, sizeof total);
}

static const ev_catalog *const MARKS[] = {&(const ev_catalog){.name = "mark", .scope = EV_SCOPE_LIBRARY,
                                                              .entries = (const ev_entry *const[]){&NOTE}, .entry_count = 1}};
static const ev_entry *const SHOP_ENTRIES[] = {&ASK, &ANSWER, &NOTE};
static const ev_catalog SHOP_CATALOG = {.name = "shop.desk", .scope = 1, .entries = SHOP_ENTRIES, .entry_count = 3,
                                        .libraries = MARKS, .library_count = 1};
static const ev_entry *const SHOP_FOREIGN[] = {&PAY};
static const ev_catalog SHOP_OTHERS = {.name = "shop.foreign", .scope = EV_SCOPE_FOREIGN, .entries = SHOP_FOREIGN, .entry_count = 1};
static const ev_entry *const TILL_ENTRIES[] = {&PAY, &NOTE};
static const ev_catalog TILL_CATALOG = {.name = "till.drawer", .scope = 1, .entries = TILL_ENTRIES, .entry_count = 2,
                                        .libraries = MARKS, .library_count = 1};

static const ev_emit PAY_EMIT[] = {{.kind = SHOP_PAY, .most = 1, .entry = &PAY}};
static const ev_emit ANSWER_EMIT[] = {{.kind = SHOP_ANSWER, .most = 1, .entry = &ANSWER}};
static const ev_emit NOTE_EMIT[] = {{.kind = TILL_NOTE, .most = 1, .entry = &NOTE}};
static const ev_handler DESK_HANDLERS[] = {
    {.kind = SHOP_ASK, .least = sizeof(place_sum), .entry = &ASK, .handle = on_ask, .emits = PAY_EMIT, .emit_count = 1},
    {.kind = SHOP_NOTE, .least = sizeof(place_sum), .entry = &NOTE, .handle = on_note, .emits = ANSWER_EMIT, .emit_count = 1},
};
static const ev_handler DRAWER_HANDLERS[] = {
    {.kind = TILL_PAY, .least = sizeof(place_sum), .entry = &PAY, .handle = on_pay, .emits = NOTE_EMIT, .emit_count = 1},
};
static const ev_fold LEDGER_FOLDS[] = {{.kind = SHOP_ASK, .least = sizeof(place_sum), .entry = &ASK, .fold = add_amount}};
static const ev_fold DRAWER_FOLDS[] = {{.kind = TILL_PAY, .least = sizeof(place_sum), .entry = &PAY, .fold = add_amount}};
static const ev_selector LEDGER_SELECTORS[] = {
    {.name = "desk.sum", .offset = 8, .bytes = sizeof(int64_t), .folds = LEDGER_FOLDS, .fold_count = 1}};
static const ev_selector DRAWER_SELECTORS[] = {
    {.name = "drawer.sum", .offset = 0, .bytes = sizeof(int64_t), .folds = DRAWER_FOLDS, .fold_count = 1}};
static const ev_read DESK_READS[] = {{.selector = "desk.sum", .bytes = sizeof(int64_t)}};

static const ev_module DESK = {.name = "desk.clerk", .handlers = DESK_HANDLERS, .handler_count = 2, .reads = DESK_READS,
                               .read_count = 1, .state_bytes = 12};
static const ev_module LEDGER = {.name = "desk.ledger", .selectors = LEDGER_SELECTORS, .selector_count = 1, .state_bytes = PLACE_STATE};
static const ev_module DRAWER = {.name = "drawer.box", .handlers = DRAWER_HANDLERS, .handler_count = 1,
                                 .selectors = DRAWER_SELECTORS, .selector_count = 1, .state_bytes = PLACE_STATE};

static _Alignas(8) unsigned char desk_state[16];
static _Alignas(8) unsigned char ledger_state[PLACE_STATE];
static _Alignas(8) unsigned char drawer_state[PLACE_STATE];
static const int64_t ledger_first[3] = {3, 100, 5};

static const ev_instance SHOP_INSTANCES[] = {
    {.module = &DESK, .state = desk_state, .state_bytes = 12},
    {.module = &LEDGER, .state = ledger_state, .initial = ledger_first, .state_bytes = PLACE_STATE},
};
static const ev_instance TILL_INSTANCES[] = {{.module = &DRAWER, .state = drawer_state, .state_bytes = PLACE_STATE}};
static const ev_subsystem SHOP_PARTS[] = {{.name = "desk", .catalog = &SHOP_CATALOG, .instances = SHOP_INSTANCES, .instance_count = 2}};
static const ev_subsystem TILL_PARTS[] = {{.name = "drawer", .catalog = &TILL_CATALOG, .instances = TILL_INSTANCES, .instance_count = 1}};
static const ev_kind_ref SHOP_INPUTS[] = {{.kind = SHOP_ASK, .entry = &ASK}};
static const ev_kind_ref SHOP_OUTLETS[] = {{.kind = SHOP_ANSWER, .entry = &ANSWER}};
static const ev_system SHOP_SYSTEM = {.name = "shop", .subsystems = SHOP_PARTS, .subsystem_count = 1, .foreign = &SHOP_OTHERS,
                                      .inputs = SHOP_INPUTS, .input_count = 1, .outlets = SHOP_OUTLETS, .outlet_count = 1,
                                      .step_bytes = 1024, .inbox_bytes = 1024, .inbox_inputs = 4};
static const ev_system TILL_SYSTEM = {.name = "till", .subsystems = TILL_PARTS, .subsystem_count = 1, .step_bytes = 1024};
static const ev_system *const PLACE_SYSTEMS[] = {&SHOP_SYSTEM, &TILL_SYSTEM};
static const ev_route PLACE_ROUTES[] = {
    {.from = SHOP, .from_kind = SHOP_PAY, .into = TILL, .into_kind = TILL_PAY, .entry = &PAY},
    {.from = TILL, .from_kind = TILL_NOTE, .into = SHOP, .into_kind = SHOP_NOTE, .entry = &NOTE},
};
static const ev_application PLACE_APP = {.name = "place", .systems = PLACE_SYSTEMS, .system_count = 2,
                                         .routes = PLACE_ROUTES, .route_count = 2};

static const ev_entry THIRD_TICK = {.name = "room.tick", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(place_sum), .fields = SUM_FIELDS, .field_count = 2};
static const ev_entry *const THIRD_ENTRIES[] = {&THIRD_TICK};
static const ev_catalog THIRD_CATALOG = {.name = "back.room", .scope = 1, .entries = THIRD_ENTRIES, .entry_count = 1};
static const ev_module THIRD_MODULE = {.name = "room.clerk", .state_bytes = 8};
static _Alignas(8) unsigned char third_state[8];
static const ev_instance THIRD_INSTANCES[] = {{.module = &THIRD_MODULE, .state = third_state, .state_bytes = 8}};
static const ev_subsystem THIRD_PARTS[] = {{.name = "room", .catalog = &THIRD_CATALOG, .instances = THIRD_INSTANCES, .instance_count = 1}};
static const ev_system THIRD_SYSTEM = {.name = "back", .subsystems = THIRD_PARTS, .subsystem_count = 1, .step_bytes = 1024};
static const ev_system *const WIDE_SYSTEMS[] = {&SHOP_SYSTEM, &TILL_SYSTEM, &THIRD_SYSTEM};
static const ev_application WIDE_APP = {.name = "wide", .systems = WIDE_SYSTEMS, .system_count = 3,
                                        .routes = PLACE_ROUTES, .route_count = 2};

static evdry_kit_room rooms[2];
static unsigned char kept[EVDRY_KIT_VIEW_BYTES];
static evdry_config place_setup;
static evdry_report place_report;
static evdry_need_args place_need_args;
static evdry_need_bytes place_need;
static rawfile_record place_made[4];

static const evdry_twin_ops place_twin_ops = {.begin = evdry_kit_begin, .forget = evdry_kit_forget};

static void prepare_place(evdry_kit_room *room, const ev_system *target, const ev_application *application,
                          uint16_t system) {
    memset(room, 0, sizeof *room);
    memset(room->twin.true_bytes, 0xA5, sizeof room->twin.true_bytes);
    room->twin.state = EVDRY_KIT_RESTS;
    place_setup = (evdry_config){
        .system = target,
        .application = application,
        .system_index = system,
        .twin = {.true_base = room->twin.true_bytes, .view_bytes = EVDRY_KIT_VIEW_BYTES, .ops = &place_twin_ops,
                 .context = &room->twin},
        .true_tables = {room->true_kinds, EVDRY_KIT_KINDS_CAP, room->true_refs, EVDRY_KIT_REFS_CAP, room->true_instances,
                        EVDRY_KIT_INST_CAP},
        .trial_tables = {room->trial_kinds, EVDRY_KIT_KINDS_CAP, room->trial_refs, EVDRY_KIT_REFS_CAP, room->trial_instances,
                         EVDRY_KIT_INST_CAP},
        .check_states = true,
    };
}

static void place_config(uint16_t system) {
    prepare_place(&rooms[system], PLACE_SYSTEMS[system], &PLACE_APP, system);
}

typedef struct place_ask {
    uint16_t system;
    uint16_t kind;
    int64_t amount;
    bool received;
} place_ask;

static evdry_rc place_step(const place_ask *ask, rawfile_record *made) {
    evdry_kit_room *room = &rooms[ask->system];
    place_sum sum = {.request = 7, .amount = ask->amount};
    rawfile_origin origin = {.system = ask->system == SHOP ? TILL + 1u : SHOP + 1u, .seq = 1, .offset = 64, .crc = 5};
    evstep_input input = {.system = ask->system, .stored = true, .origin = ask->received ? &origin : NULL,
                          .head = {.len = sizeof sum, .kind = ask->kind, .seq = evdry_next_seq(&room->dry), .time_us = 9},
                          .payload = (const unsigned char *)&sum};
    evstep_area area = {.bytes = room->area, .cap = sizeof room->area};
    evstep_result result = {0};
    evdry_rc tried;
    uint32_t place = 0;
    memset(room->area, 0, sizeof room->area);
    tried = evdry_try(&room->dry, &input, &area, &result);
    for (uint32_t row = 0; tried == EVDRY_OK && row < result.records; row++) {
        if (!rawfile_parse(room->area + place, result.bytes - place, place, &made[row])) return EVDRY_INVALID;
        place += made[row].size;
    }
    return tried;
}

static int64_t amount_of(const rawfile_record *record) {
    place_sum sum;
    memcpy(&sum, record->payload, sizeof sum);
    return sum.amount;
}

static void check_untouched(ctest_t *test) {
    static const unsigned char blank[PLACE_STATE];
    CHECK_EQ_MEM(test, desk_state, sizeof desk_state, blank, sizeof desk_state);
    CHECK_EQ_MEM(test, ledger_state, sizeof ledger_state, ledger_first, sizeof ledger_first);
    CHECK_EQ_MEM(test, drawer_state, sizeof drawer_state, blank, sizeof drawer_state);
}

static void t_a_system_of_an_application_is_tried_in_its_place(ctest_t *test) {
    int64_t sum = 0;
    place_config(SHOP);
    CHECK_EQ_I64(test, evdry_open(&rooms[SHOP].dry, &place_setup, &place_report), EVDRY_OK);
    CHECK_EQ_MEM(test, rooms[SHOP].twin.true_bytes + 12, 4, "\0\0\0", 4);
    CHECK_EQ_I64(test, place_step(&(place_ask){SHOP, SHOP_ASK, 20, false}, place_made), EVDRY_OK);
    CHECK_EQ_U64(test, place_made[1].head.kind, SHOP_PAY);
    CHECK_EQ_I64(test, evdry_take(&rooms[SHOP].dry, &place_made[0]), EVDRY_OK);
    CHECK_EQ_I64(test, evdry_take(&rooms[SHOP].dry, &place_made[1]), EVDRY_OK);
    memcpy(kept, rooms[SHOP].twin.true_bytes, sizeof kept);
    CHECK_EQ_I64(test, place_step(&(place_ask){SHOP, SHOP_NOTE, 1, true}, place_made), EVDRY_OK);
    CHECK_EQ_U64(test, place_made[0].type, RAWFILE_RECEIVED);
    CHECK_EQ_U64(test, place_made[1].head.kind, SHOP_ANSWER);
    CHECK_EQ_I64(test, amount_of(&place_made[1]), 120);
    CHECK_EQ_MEM(test, kept, sizeof kept, rooms[SHOP].twin.true_bytes, sizeof kept);
    memcpy(&sum, evdry_state(&rooms[SHOP].dry, 0, NULL), sizeof sum);
    CHECK_EQ_I64(test, sum, 120);
    CHECK_EQ_I64(test, evdry_clear(&rooms[SHOP].dry), EVDRY_OK);
    memcpy(&sum, evdry_state(&rooms[SHOP].dry, 0, NULL), sizeof sum);
    CHECK_EQ_I64(test, sum, 100);
    check_untouched(test);
}

static void t_a_kind_that_leaves_only_by_a_route_is_made(ctest_t *test) {
    place_config(TILL);
    CHECK_EQ_I64(test, evdry_open(&rooms[TILL].dry, &place_setup, &place_report), EVDRY_OK);
    CHECK_EQ_I64(test, place_step(&(place_ask){TILL, TILL_PAY, 20, true}, place_made), EVDRY_OK);
    CHECK_EQ_U64(test, place_made[1].system, TILL + 1u);
    CHECK_EQ_U64(test, place_made[1].head.kind, TILL_NOTE);
    CHECK_EQ_I64(test, place_step(&(place_ask){TILL, TILL_NOTE, 20, true}, place_made), EVDRY_NOT_INPUT);
    check_untouched(test);
}

static void t_the_need_of_a_place_is_exact(ctest_t *test) {
    place_config(SHOP);
    place_need_args = (evdry_need_args){.system = place_setup.system, .application = &PLACE_APP, .system_index = SHOP};
    CHECK_EQ_I64(test, evdry_need(&place_need_args, &place_need, &place_report), EVDRY_OK);
    CHECK_EQ_U64(test, place_need.state_bytes, 16 + PLACE_STATE);
    CHECK_EQ_U64(test, place_need.table_bytes, 0);
    place_setup.twin.view_bytes = place_need.state_bytes;
    CHECK_EQ_I64(test, evdry_open(&rooms[SHOP].dry, &place_setup, &place_report), EVDRY_OK);
    CHECK_EQ_U64(test, rooms[SHOP].twin.true_bytes[place_need.state_bytes], 0xA5);
    place_setup.twin.view_bytes -= 8;
    CHECK_EQ_I64(test, evdry_open(&rooms[SHOP].dry, &place_setup, &place_report), EVDRY_MEMORY);
    place_setup.twin.view_bytes += 8;
    place_setup.true_tables.kind_cap = place_need.kinds - 1u;
    CHECK_EQ_I64(test, evdry_open(&rooms[SHOP].dry, &place_setup, &place_report), EVDRY_MEMORY);
}

static void t_a_wrong_place_is_refused(ctest_t *test) {
    place_config(SHOP);
    place_setup.system_index = TILL;
    CHECK_EQ_I64(test, evdry_open(&rooms[SHOP].dry, &place_setup, &place_report), EVDRY_ARG);
    place_setup.system_index = 2;
    CHECK_EQ_I64(test, evdry_open(&rooms[SHOP].dry, &place_setup, &place_report), EVDRY_ARG);
}

static void t_a_third_system_opens_in_its_place(ctest_t *test) {
    evdry_kit_room *room = &rooms[SHOP];
    prepare_place(room, &THIRD_SYSTEM, &WIDE_APP, 2);
    place_need_args = (evdry_need_args){.system = &THIRD_SYSTEM, .application = &WIDE_APP, .system_index = 2};
    CHECK_EQ_I64(test, evdry_need(&place_need_args, &place_need, &place_report), EVDRY_OK);
    CHECK_EQ_U64(test, place_need.state_bytes, 8);
    CHECK_EQ_I64(test, evdry_open(&room->dry, &place_setup, &place_report), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_system(&room->dry), 2);
    evdry_close(&room->dry);
    place_setup.system_index = 3;
    CHECK_EQ_I64(test, evdry_open(&room->dry, &place_setup, &place_report), EVDRY_ARG);
}

static const ev_system BAD_SUB_SYSTEM = {.name = "bad", .subsystems = NULL, .subsystem_count = 1, .step_bytes = 1024};
static const ev_system *const BAD_SUB_SYSTEMS[] = {&BAD_SUB_SYSTEM};
static const ev_application BAD_SUB_APP = {.name = "bad", .systems = BAD_SUB_SYSTEMS, .system_count = 1};

static const ev_instance NULL_MOD_INSTANCES[] = {{.module = NULL, .state = desk_state, .state_bytes = 12}};
static const ev_subsystem NULL_MOD_PARTS[] = {{.name = "desk", .catalog = &SHOP_CATALOG, .instances = NULL_MOD_INSTANCES,
                                               .instance_count = 1}};
static const ev_system NULL_MOD_SYSTEM = {.name = "nullmod", .subsystems = NULL_MOD_PARTS, .subsystem_count = 1,
                                          .step_bytes = 1024};
static const ev_system *const NULL_MOD_SYSTEMS[] = {&NULL_MOD_SYSTEM};
static const ev_application NULL_MOD_APP = {.name = "nullmod", .systems = NULL_MOD_SYSTEMS, .system_count = 1};

static void t_malformed_application_returns_limit(ctest_t *test) {
    evdry_kit_room *room = &rooms[SHOP];
    prepare_place(room, &BAD_SUB_SYSTEM, &BAD_SUB_APP, 0);
    place_need_args = (evdry_need_args){.system = &BAD_SUB_SYSTEM, .application = &BAD_SUB_APP, .system_index = 0};
    CHECK_EQ_I64(test, evdry_need(&place_need_args, &place_need, &place_report), EVDRY_LIMIT);
    CHECK_EQ_I64(test, evdry_open(&room->dry, &place_setup, &place_report), EVDRY_LIMIT);
    prepare_place(room, &NULL_MOD_SYSTEM, &NULL_MOD_APP, 0);
    place_need_args = (evdry_need_args){.system = &NULL_MOD_SYSTEM, .application = &NULL_MOD_APP, .system_index = 0};
    CHECK_EQ_I64(test, evdry_need(&place_need_args, &place_need, &place_report), EVDRY_LIMIT);
    CHECK_EQ_I64(test, evdry_open(&room->dry, &place_setup, &place_report), EVDRY_LIMIT);
}

CTEST_SUITE("evdry_place", {"a_system_of_an_application_is_tried_in_its_place", t_a_system_of_an_application_is_tried_in_its_place},
            {"a_kind_that_leaves_only_by_a_route_is_made", t_a_kind_that_leaves_only_by_a_route_is_made},
            {"the_need_of_a_place_is_exact", t_the_need_of_a_place_is_exact},
            {"a_wrong_place_is_refused", t_a_wrong_place_is_refused},
            {"a_third_system_opens_in_its_place", t_a_third_system_opens_in_its_place},
            {"malformed_application_returns_limit", t_malformed_application_returns_limit})
