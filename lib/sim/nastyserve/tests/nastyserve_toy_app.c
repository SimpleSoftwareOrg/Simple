#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/nastyserve/tests/nastyserve_toy.h"
#include "lib/sim/testfit/testfit.h"

enum {
    TOY_STEP_BYTES = 1048576,
    TOY_INBOX_BYTES = 262144,
    TOY_INBOX_INPUTS = 4,
    TOY_MEMORY_BYTES = 8388608,
    TOY_SCRATCH_BYTES = 16384,
    TOY_KINDS = 64,
    TOY_REFS = 128,
    TOY_INSTANCES = 4,
    TOY_BLOCK_BYTES = 512,
    TOY_GROUP_STEPS = 8,
    TOY_PART_BYTES = 40,
    TOY_ORDER_BYTES = 32,
    TOY_TAIL_BYTES = 80,
    TOY_TRIES = 3,
    TOY_START_BY_US = 5000000,
    TOY_MS_US = 1000
};

typedef struct toy_state {
    endpoints_state table;
    signin_store keys;
    nastytoy_book book;
} toy_state;

typedef struct toy_room {
    evplan_kind kinds[TOY_KINDS];
    evplan_ref refs[TOY_REFS];
    evplan_instance instances[TOY_INSTANCES];
    _Alignas(16) unsigned char scratch[TOY_SCRATCH_BYTES];
    _Alignas(16) unsigned char memory[TOY_MEMORY_BYTES];
} toy_room;

typedef struct toy_placed {
    uint64_t number;
} toy_placed;

nastytoy_plan nastytoy_given;

static const char METHOD[] = "POST";
static const char THANKS[] = "HTTP/1.1 200 X\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static toy_state desk_state;
static toy_room room;
static evhost_config hosting;

static const toy_state desk_initial = {
    .table = {.rows = {.endpoint_count = 1,
                       .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                                      .accepted = 1}}}}};

static const ev_field placed_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(toy_placed, number), .count = 1}};
static const ev_entry placed_entry = {.name = "toy.placed", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                      .fixed_bytes = sizeof(toy_placed), .fields = placed_fields, .field_count = 1};

static void put(ev_out *out, uint16_t kind, const void *payload, uint32_t bytes) {
    unsigned char *place = ev_reserve(out, kind, bytes);
    if (place == NULL) return;
    memcpy(place, payload, bytes);
    ev_commit(out);
}

static uint32_t put_template(core_buf_t *text, core_str_t literal) {
    char bytes[TOY_PART_BYTES];
    core_buf_t made;
    cred_writer writer = {.out = &made};
    CORE_BUF_START(&made, bytes);
    cred_put_literal(&writer, literal);
    core_buf_put_str(text, core_buf_str(&made));
    return testfit_u32(core_buf_len(&made));
}

static core_str_t order_text(char *place, uint64_t number) {
    core_buf_t text;
    core_buf_start(&text, place, TOY_ORDER_BYTES);
    core_buf_put_str(&text, core_str_from_cstr("{\"number\":"));
    core_buf_put_u64(&text, number);
    core_buf_put_char(&text, '}');
    return core_buf_str(&text);
}

static void put_request(ev_out *out, int64_t time_us, uint64_t number) {
    outcall_request fixed = {.start_by_us = time_us + TOY_START_BY_US, .budget_ms = NASTYTOY_BUDGET_MS,
                             .answer_max = NASTYTOY_BODY_BYTES, .method_bytes = sizeof METHOD - 1u};
    char order[TOY_ORDER_BYTES];
    char tail[sizeof fixed + TOY_TAIL_BYTES];
    core_buf_t text;
    core_buf_start(&text, tail + sizeof fixed, sizeof tail - sizeof fixed);
    core_buf_put_str(&text, core_str_from_cstr(METHOD));
    core_buf_put_str(&text, core_str_from_cstr(nastytoy_given.host));
    fixed.host_bytes = testfit_u16(core_buf_len(&text) - fixed.method_bytes);
    fixed.path_bytes = testfit_u16(put_template(&text, core_str_from_cstr(nastytoy_given.path)));
    fixed.body_bytes = put_template(&text, order_text(order, number));
    fixed.deadline_us = fixed.start_by_us + (int64_t)NASTYTOY_BUDGET_MS * TOY_MS_US;
    memcpy(tail, &fixed, sizeof fixed);
    put(out, NASTYTOY_REQUEST, tail, testfit_u32(sizeof fixed + core_buf_len(&text)));
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const nastytoy_book *book = ev_view_state(view, 0, sizeof(nastytoy_book));
    toy_placed placed;
    clock_tick tick;
    clock_wake wake = {.after_s = 1};
    memcpy(&tick, payload, sizeof tick);
    if (book == NULL || book->placed >= nastytoy_given.orders) return;
    placed.number = book->placed + 1u;
    wake.from_s = tick.at_s;
    put(out, NASTYTOY_PLACED, &placed, sizeof placed);
    put_request(out, head->time_us, placed.number);
    put(out, NASTYTOY_WAKE, &wake, sizeof wake);
}

static void on_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const nastytoy_book *book = ev_view_state(view, 0, sizeof(nastytoy_book));
    outcall_answered fixed;
    memcpy(&fixed, payload, sizeof fixed);
    if (book == NULL || !nastytoy_given.repeats || fixed.outcome == HTTPS_ANSWERED) return;
    if (book->asked - book->placed < TOY_TRIES) put_request(out, head->time_us, book->placed);
}

static void on_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_received received;
    http_send fixed = {.total = sizeof THANKS - 1u, .bytes = sizeof THANKS - 1u, .last = 1};
    unsigned char answer[sizeof fixed + sizeof THANKS - 1u];
    (void)view;
    (void)head;
    memcpy(&received, payload, sizeof received);
    fixed.conn = received.conn;
    memcpy(answer, &fixed, sizeof fixed);
    memcpy(answer + sizeof fixed, THANKS, sizeof THANKS - 1u);
    put(out, NASTYTOY_SEND, answer, sizeof answer);
}

static void fold_nothing(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void fold_placed(void *state, const ev_head *head, const unsigned char *payload) {
    nastytoy_book *book = state;
    (void)head;
    (void)payload;
    book->placed++;
}

static void fold_request(void *state, const ev_head *head, const unsigned char *payload) {
    nastytoy_book *book = state;
    (void)head;
    (void)payload;
    book->asked++;
}

static void fold_answered(void *state, const ev_head *head, const unsigned char *payload) {
    nastytoy_book *book = state;
    outcall_answered fixed;
    core_str_t body = {.ptr = (const char *)payload + sizeof fixed, .len = head->len - sizeof fixed};
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.outcome == HTTPS_TIMEOUT) book->timed_out++;
    else if (core_str_find(body, core_str_from_cstr("\"state\":\"paid\"")) != CORE_NPOS) book->paid++;
    else book->failed++;
}

static void fold_received(void *state, const ev_head *head, const unsigned char *payload) {
    nastytoy_book *book = state;
    (void)payload;
    book->messages++;
    book->message_us = head->time_us;
}

static const ev_emit tick_emits[] = {{.kind = NASTYTOY_PLACED, .most = 1, .entry = &placed_entry},
                                     {.kind = NASTYTOY_REQUEST, .most = 1, .entry = &outcall_request_entry},
                                     {.kind = NASTYTOY_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit answered_emits[] = {{.kind = NASTYTOY_REQUEST, .most = 1, .entry = &outcall_request_entry}};
static const ev_emit received_emits[] = {{.kind = NASTYTOY_SEND, .most = 1, .entry = &http_send_entry}};

static const ev_handler desk_handlers[] = {
    {.kind = NASTYTOY_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = on_tick,
     .emits = tick_emits, .emit_count = sizeof tick_emits / sizeof tick_emits[0]},
    {.kind = NASTYTOY_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = on_answered, .emits = answered_emits, .emit_count = 1},
    {.kind = NASTYTOY_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .handle = on_received, .emits = received_emits, .emit_count = 1}};

static const ev_fold table_folds[] = {
    {.kind = NASTYTOY_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = fold_nothing},
    {.kind = NASTYTOY_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = fold_nothing},
    {.kind = NASTYTOY_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = fold_nothing},
    {.kind = NASTYTOY_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = fold_nothing}};

static const ev_fold book_folds[] = {
    {.kind = NASTYTOY_PLACED, .least = sizeof(toy_placed), .entry = &placed_entry, .fold = fold_placed},
    {.kind = NASTYTOY_REQUEST, .least = sizeof(outcall_request), .entry = &outcall_request_entry, .fold = fold_request},
    {.kind = NASTYTOY_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .fold = fold_answered},
    {.kind = NASTYTOY_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = fold_received}};

static const ev_selector desk_selectors[] = {
    {.name = "toy.table", .offset = offsetof(toy_state, table), .bytes = sizeof(endpoints_state),
     .folds = table_folds, .fold_count = sizeof table_folds / sizeof table_folds[0]},
    {.name = "toy.keys", .offset = offsetof(toy_state, keys), .bytes = sizeof(signin_store)},
    {.name = "toy.book", .offset = offsetof(toy_state, book), .bytes = sizeof(nastytoy_book),
     .folds = book_folds, .fold_count = sizeof book_folds / sizeof book_folds[0]}};

static const ev_read desk_reads[] = {{.selector = "toy.book", .bytes = sizeof(nastytoy_book)}};

static const ev_module desk_module = {.name = "toy.desk", .handlers = desk_handlers,
                                      .handler_count = sizeof desk_handlers / sizeof desk_handlers[0],
                                      .reads = desk_reads, .read_count = 1, .selectors = desk_selectors,
                                      .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
                                      .state_bytes = sizeof(toy_state)};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &desk_state, .initial = &desk_initial, .state_bytes = sizeof desk_state}};

static const ev_entry *const desk_entries[] = {
    &clock_tick_entry, &clock_wake_entry,    &http_received_entry,  &http_refused_entry,    &http_closed_entry,
    &http_send_entry,  &signin_issuer_entry, &io_blob_stored_entry, &outcall_request_entry, &outcall_answered_entry,
    &placed_entry};
static const ev_catalog *const desk_libraries[] = {&clock_library, &http_library, &signin_library, &io_library,
                                                   &outcall_library};
static const ev_catalog desk_catalog = {.name = "front.toy", .scope = 1, .entries = desk_entries,
                                        .entry_count = sizeof desk_entries / sizeof desk_entries[0],
                                        .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};
static const ev_subsystem front_subsystems[] = {
    {.name = "toy", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref front_inputs[] = {
    {.kind = NASTYTOY_TICK, .entry = &clock_tick_entry},       {.kind = NASTYTOY_RECEIVED, .entry = &http_received_entry},
    {.kind = NASTYTOY_REFUSED, .entry = &http_refused_entry},  {.kind = NASTYTOY_CLOSED, .entry = &http_closed_entry},
    {.kind = NASTYTOY_ISSUER, .entry = &signin_issuer_entry},  {.kind = NASTYTOY_STORED, .entry = &io_blob_stored_entry},
    {.kind = NASTYTOY_ANSWERED, .entry = &outcall_answered_entry}};
static const ev_kind_ref front_outlets[] = {{.kind = NASTYTOY_WAKE, .entry = &clock_wake_entry},
                                            {.kind = NASTYTOY_SEND, .entry = &http_send_entry},
                                            {.kind = NASTYTOY_RECEIVED, .entry = &http_received_entry},
                                            {.kind = NASTYTOY_REQUEST, .entry = &outcall_request_entry}};

static const ev_system front_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0], .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0], .step_bytes = TOY_STEP_BYTES,
    .inbox_bytes = TOY_INBOX_BYTES, .inbox_inputs = TOY_INBOX_INPUTS};
static const ev_system *const toy_systems[] = {&front_system};
static const ev_application toy_application = {.name = "nastytoy", .systems = toy_systems, .system_count = 1};

const evhost_config *nastytoy_hosting(void) {
    memset(&hosting, 0, sizeof hosting);
    memset(&desk_state, 0, sizeof desk_state);
    hosting.application = &toy_application;
    hosting.tables = (evplan_tables){room.kinds, TOY_KINDS, room.refs, TOY_REFS, room.instances, TOY_INSTANCES};
    hosting.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    hosting.scratch = room.scratch;
    hosting.scratch_bytes = sizeof room.scratch;
    hosting.group_bytes = TOY_STEP_BYTES;
    hosting.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    hosting.block_bytes = TOY_BLOCK_BYTES;
    hosting.group_steps = TOY_GROUP_STEPS;
    return &hosting;
}
