#include <stddef.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"
#include "lib/sim/testfit/testfit.h"

enum {
    TOY_STEP_BYTES = 16 * EV_MAX_EVENT_BYTES,
    TOY_INBOX_BYTES = 4 * EV_MAX_EVENT_BYTES,
    TOY_INBOX_INPUTS = 4,
    TOY_MEMORY_BYTES = 8 * 1024 * 1024,
    TOY_SCRATCH_BYTES = 64 * 1024,
    TOY_KINDS = 64,
    TOY_REFS = 128,
    TOY_INSTANCES = 4,
    TOY_BLOCK_BYTES = 512,
    TOY_GROUP_STEPS = 8,
    TOY_SECOND_US = 1000000,
    TOY_MS_US = 1000
};

typedef struct toy_number {
    uint64_t number;
} toy_number;

typedef struct toy_state {
    endpoints_state table;
    signin_store keys;
    judgetoy_view view;
    toy_number owed;
    judgetoy_guests guests;
    toy_number served;
} toy_state;

typedef struct toy_room {
    evplan_kind kinds[TOY_KINDS];
    evplan_ref refs[TOY_REFS];
    evplan_instance instances[TOY_INSTANCES];
    _Alignas(16) unsigned char memory[TOY_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[TOY_SCRATCH_BYTES];
} toy_room;

judgetoy_plan judgetoy_given;

static toy_state desk_state;
static toy_room room;
static evhost_config hosting;
static char page[JUDGETOY_SCREEN_BYTES];
static char body[JUDGETOY_SCREEN_BYTES];
static uint64_t numbers_given;
static uint64_t folds_run;
static uint64_t handled_by_process;
static bool reads_the_log;

static const toy_state desk_initial = {
    .table = {.rows = {.endpoint_count = 1,
                       .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                                      .accepted = 1}}}}};

static const ev_field number_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(toy_number, number), .count = 1}};
static const ev_entry added_entry = {.name = "toy.added", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(toy_number), .fields = number_fields, .field_count = 1};
static const ev_entry chain_entry = {.name = "toy.chain", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(toy_number), .fields = number_fields, .field_count = 1};
static const ev_entry link_entry = {.name = "toy.link", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(toy_number), .fields = number_fields, .field_count = 1};
static const ev_entry due_entry = {.name = "toy.due", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(toy_number), .fields = number_fields, .field_count = 1};
static const ev_entry lost_entry = {.name = "toy.lost", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(toy_number), .fields = number_fields, .field_count = 1};
static const ev_entry not_known_entry = {.name = "toy.not_known", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                         .fixed_bytes = sizeof(toy_number), .fields = number_fields,
                                         .field_count = 1};

static bool says(const ev_head *head, const unsigned char *payload, const char *word) {
    core_str_t line = {(const char *)payload + UI_ACTION_BYTES, head->len - UI_ACTION_BYTES};
    return core_str_eq(line, core_str_from_cstr(word));
}

static void put(ev_out *out, uint16_t kind, const void *payload, uint32_t bytes) {
    unsigned char *place = ev_reserve(out, kind, bytes);
    if (place == NULL) return;
    memcpy(place, payload, bytes);
    ev_commit(out);
}

static void put_number(ev_out *out, uint16_t kind, uint64_t number) {
    toy_number fixed = {.number = number};
    put(out, kind, &fixed, sizeof fixed);
}

static void put_wake(ev_out *out, uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    if (after_s > 0) put(out, JUDGETOY_WAKE, &wake, sizeof wake);
}

static void put_go(ev_out *out, const ev_head *head) {
    outcall_go sent = {.start_by_us = head->time_us, .call = 1, .service = 1, .operation = 1,
                       .budget_ms = JUDGETOY_CALL_BUDGET_MS, .attempt = 1};
    sent.deadline_us = head->time_us + (int64_t)JUDGETOY_CALL_BUDGET_MS * TOY_MS_US;
    if (judgetoy_given.deadline_us != 0) sent.deadline_us = judgetoy_given.deadline_us;
    put(out, JUDGETOY_GO, &sent, sizeof sent);
}

static bool call_under_way(const ev_view *view) {
    const judgetoy_view *now = ev_view_state(view, 0, sizeof(judgetoy_view));
    return now != NULL && now->go_seq != 0;
}

static void on_action(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    handled_by_process++;
    if (says(head, payload, "away") || says(head, payload, "back")) return;
    if (says(head, payload, "call") && !call_under_way(view)) {
        put_go(out, head);
        return;
    }
    if (!says(head, payload, "add")) {
        if (!judgetoy_given.deaf) put_number(out, JUDGETOY_NOT_KNOWN, 1);
        return;
    }
    numbers_given++;
    put_number(out, JUDGETOY_ADDED, judgetoy_given.odd_record ? numbers_given : 1);
    for (uint32_t index = 0; index < judgetoy_given.chains; index++) put_number(out, JUDGETOY_CHAIN, index);
    if (judgetoy_given.owed_s > 0) put_wake(out, 1, 0);
}

static core_str_t body_of(const ev_view *view) {
    const judgetoy_shown seen = {.view = ev_view_state(view, 0, sizeof(judgetoy_view)),
                                 .guests = ev_view_state(view, 2, sizeof(judgetoy_guests)),
                                 .served = ev_view_state(view, 3, sizeof(toy_number))};
    core_buf_t text;
    if (seen.view == NULL || seen.guests == NULL || seen.served == NULL) return (core_str_t){NULL, 0};
    if (!core_buf_init(&text, body, sizeof body) || !judgetoy_draw(&seen, &text)) return (core_str_t){NULL, 0};
    return (core_str_t){body, core_buf_len(&text)};
}

static void on_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    core_str_t drawn = body_of(view);
    http_send fixed = {.last = 1};
    unsigned char *place;
    core_buf_t text;
    (void)head;
    memcpy(&fixed.conn, payload, sizeof fixed.conn);
    if (!core_buf_init(&text, page, sizeof page)) return;
    core_buf_put_str(&text, core_str_from_cstr("HTTP/1.1 200 X\r\nContent-Length: "));
    core_buf_put_u64(&text, drawn.len);
    core_buf_put_str(&text, core_str_from_cstr("\r\nConnection: close\r\n\r\n"));
    core_buf_put_str(&text, drawn);
    fixed.total = testfit_u32(core_buf_len(&text));
    fixed.bytes = fixed.total;
    place = ev_reserve(out, JUDGETOY_SEND, fixed.total + HTTP_SEND_BYTES);
    if (place == NULL) return;
    memcpy(place, &fixed, sizeof fixed);
    memcpy(place + sizeof fixed, page, fixed.total);
    ev_commit(out);
}

static void on_chain(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    for (uint32_t index = 0; index < JUDGETOY_LINKS; index++) put_number(out, JUDGETOY_LINK, index);
}

static void on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    reads_the_log = false;
    if (judgetoy_given.start_loses) put_number(out, JUDGETOY_LOST, 1);
}

static void put_answer(ev_out *out, uint64_t go_seq) {
    outcall_result result = {.go_seq = go_seq, .exchanged = 1};
    outcall_done done = {.call = 1, .service = 1, .operation = 1, .attempts = 1, .outcome = OUTCALL_OUTCOME_LOST};
    if (judgetoy_given.ends_by_done) put(out, JUDGETOY_DONE, &done, sizeof done);
    else put(out, JUDGETOY_RESULT, &result, sizeof result);
}

static void on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)payload;
    if (judgetoy_given.lost_call) return;
    if (judgetoy_given.answer_after_s > 0) put_wake(out, judgetoy_given.answer_after_s, 0);
    else put_answer(out, head->seq);
}

static uint32_t seconds_until(int64_t due_us, int64_t now_us) {
    int64_t left_us = due_us - now_us;
    return ((left_us + TOY_SECOND_US - 1) / TOY_SECOND_US) & INT32_MAX;
}

static bool falls_due(const judgetoy_view *now, int64_t time_us) {
    return judgetoy_given.due_us > 0 && time_us >= judgetoy_given.due_us && now->due == 0;
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const judgetoy_view *now = ev_view_state(view, 0, sizeof(judgetoy_view));
    const toy_number *owed = ev_view_state(view, 1, sizeof(toy_number));
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    if (now == NULL || owed == NULL) return;
    if (falls_due(now, head->time_us)) put_number(out, JUDGETOY_DUE, 1);
    if (now->go_seq != 0 && head->time_us < now->answer_us) {
        put_wake(out, seconds_until(now->answer_us, head->time_us), tick.at_s);
        return;
    }
    if (now->go_seq != 0) put_answer(out, now->go_seq);
    if (owed->number > 1u) put_wake(out, 1, tick.at_s);
    else put_wake(out, judgetoy_given.wake_s, tick.at_s);
}

static void fold_nothing(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void fold_action(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_view *view = state;
    if (says(head, payload, "away")) view->away = 1;
    if (!says(head, payload, "back")) return;
    view->away = 0;
    view->trips++;
}

static void fold_added(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_view *view = state;
    (void)head;
    (void)payload;
    if (judgetoy_given.forgets && reads_the_log) return;
    view->count++;
    folds_run++;
    if (judgetoy_given.odd_state) view->odd = folds_run;
}

static void fold_go(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_view *view = state;
    (void)payload;
    if (judgetoy_given.answer_after_s == 0) return;
    view->go_seq = head->seq;
    view->answer_us = head->time_us + (int64_t)(judgetoy_given.answer_after_s - 1u) * TOY_SECOND_US;
}

static void fold_answer(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_view *view = state;
    (void)payload;
    view->go_seq = 0;
    view->answered_us = head->time_us;
}

static void fold_due(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_view *view = state;
    (void)head;
    (void)payload;
    view->due = 1;
}

static void fold_lost(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_view *view = state;
    (void)head;
    (void)payload;
    if (judgetoy_given.start_loses) view->count = 0;
}

static void fold_coming(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_guests *guests = state;
    (void)head;
    (void)payload;
    guests->here++;
    guests->came++;
}

static void fold_nobody_here(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_guests *guests = state;
    (void)head;
    (void)payload;
    guests->here = 0;
}

static void fold_leaving(void *state, const ev_head *head, const unsigned char *payload) {
    judgetoy_guests *guests = state;
    (void)head;
    (void)payload;
    if (guests->here > 0) guests->here--;
}

static void fold_served(void *state, const ev_head *head, const unsigned char *payload) {
    toy_number *served = state;
    (void)head;
    (void)payload;
    served->number++;
}

static void fold_owe(void *state, const ev_head *head, const unsigned char *payload) {
    toy_number *owed = state;
    (void)head;
    (void)payload;
    owed->number = judgetoy_given.owed_s;
}

static void fold_tick(void *state, const ev_head *head, const unsigned char *payload) {
    toy_number *owed = state;
    (void)head;
    (void)payload;
    if (owed->number > 0) owed->number--;
}

static const ev_emit action_emits[] = {{.kind = JUDGETOY_ADDED, .most = 1, .entry = &added_entry},
                                       {.kind = JUDGETOY_CHAIN, .most = JUDGETOY_CHAINS, .entry = &chain_entry},
                                       {.kind = JUDGETOY_NOT_KNOWN, .most = 1, .entry = &not_known_entry},
                                       {.kind = JUDGETOY_GO, .most = 1, .entry = &outcall_go_entry},
                                       {.kind = JUDGETOY_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit chain_emits[] = {{.kind = JUDGETOY_LINK, .most = JUDGETOY_LINKS, .entry = &link_entry}};
static const ev_emit answer_emits[] = {{.kind = JUDGETOY_RESULT, .most = 1, .entry = &outcall_result_entry},
                                       {.kind = JUDGETOY_DONE, .most = 1, .entry = &outcall_done_entry},
                                       {.kind = JUDGETOY_DUE, .most = 1, .entry = &due_entry},
                                       {.kind = JUDGETOY_WAKE, .most = 1, .entry = &clock_wake_entry}};

static const ev_emit started_emits[] = {{.kind = JUDGETOY_LOST, .most = 1, .entry = &lost_entry}};

static const ev_emit send_emits[] = {{.kind = JUDGETOY_SEND, .most = 1, .entry = &http_send_entry}};

static const ev_handler desk_handlers[] = {
    {.kind = JUDGETOY_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .handle = on_received,
     .emits = send_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = on_started,
     .emits = started_emits, .emit_count = 1},
    {.kind = JUDGETOY_UI_ACTION, .least = sizeof(ui_action), .entry = &ui_action_entry, .handle = on_action,
     .emits = action_emits, .emit_count = sizeof action_emits / sizeof action_emits[0]},
    {.kind = JUDGETOY_CHAIN, .least = sizeof(toy_number), .entry = &chain_entry, .handle = on_chain,
     .emits = chain_emits, .emit_count = 1},
    {.kind = JUDGETOY_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = on_go,
     .emits = answer_emits, .emit_count = sizeof answer_emits / sizeof answer_emits[0]},
    {.kind = JUDGETOY_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = on_tick,
     .emits = answer_emits, .emit_count = sizeof answer_emits / sizeof answer_emits[0]}};

static const ev_fold table_folds[] = {
    {.kind = JUDGETOY_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = fold_nothing}};

static const ev_fold guests_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold_nobody_here},
    {.kind = JUDGETOY_UI_OPENED, .least = sizeof(ui_opened), .entry = &ui_opened_entry, .fold = fold_coming},
    {.kind = JUDGETOY_UI_VIEWER, .least = sizeof(ui_viewer), .entry = &ui_viewer_entry, .fold = fold_coming},
    {.kind = JUDGETOY_UI_CLOSED, .least = sizeof(ui_closed), .entry = &ui_closed_entry, .fold = fold_leaving}};

static const ev_fold served_folds[] = {
    {.kind = JUDGETOY_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = fold_served},
    {.kind = JUDGETOY_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = fold_nothing},
    {.kind = JUDGETOY_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = fold_nothing}};

static const ev_fold view_folds[] = {
    {.kind = JUDGETOY_SEND, .least = sizeof(http_send), .entry = &http_send_entry, .fold = fold_nothing},
    {.kind = JUDGETOY_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = fold_nothing},
    {.kind = JUDGETOY_UI_ACTION, .least = sizeof(ui_action), .entry = &ui_action_entry, .fold = fold_action},
    {.kind = JUDGETOY_ADDED, .least = sizeof(toy_number), .entry = &added_entry, .fold = fold_added},
    {.kind = JUDGETOY_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = fold_go},
    {.kind = JUDGETOY_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry, .fold = fold_answer},
    {.kind = JUDGETOY_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry, .fold = fold_answer},
    {.kind = JUDGETOY_DUE, .least = sizeof(toy_number), .entry = &due_entry, .fold = fold_due},
    {.kind = JUDGETOY_LOST, .least = sizeof(toy_number), .entry = &lost_entry, .fold = fold_lost}};

static const ev_fold owed_folds[] = {
    {.kind = JUDGETOY_ADDED, .least = sizeof(toy_number), .entry = &added_entry, .fold = fold_owe},
    {.kind = JUDGETOY_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = fold_tick}};

static const ev_selector desk_selectors[] = {
    {.name = "toy.table", .offset = offsetof(toy_state, table), .bytes = sizeof(endpoints_state),
     .folds = table_folds, .fold_count = sizeof table_folds / sizeof table_folds[0]},
    {.name = "toy.keys", .offset = offsetof(toy_state, keys), .bytes = sizeof(signin_store)},
    {.name = "toy.view", .offset = offsetof(toy_state, view), .bytes = sizeof(judgetoy_view),
     .folds = view_folds, .fold_count = sizeof view_folds / sizeof view_folds[0]},
    {.name = "toy.owed", .offset = offsetof(toy_state, owed), .bytes = sizeof(toy_number),
     .folds = owed_folds, .fold_count = sizeof owed_folds / sizeof owed_folds[0]},
    {.name = "toy.guests", .offset = offsetof(toy_state, guests), .bytes = sizeof(judgetoy_guests),
     .folds = guests_folds, .fold_count = sizeof guests_folds / sizeof guests_folds[0]},
    {.name = "toy.served", .offset = offsetof(toy_state, served), .bytes = sizeof(toy_number),
     .folds = served_folds, .fold_count = sizeof served_folds / sizeof served_folds[0]}};

static const ev_read desk_reads[] = {{.selector = "toy.view", .bytes = sizeof(judgetoy_view)},
                                     {.selector = "toy.owed", .bytes = sizeof(toy_number)},
                                     {.selector = "toy.guests", .bytes = sizeof(judgetoy_guests)},
                                     {.selector = "toy.served", .bytes = sizeof(toy_number)}};

static const ev_module desk_module = {.name = "toy.desk", .handlers = desk_handlers,
                                      .handler_count = sizeof desk_handlers / sizeof desk_handlers[0],
                                      .reads = desk_reads, .read_count = sizeof desk_reads / sizeof desk_reads[0], .selectors = desk_selectors,
                                      .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
                                      .state_bytes = sizeof(toy_state)};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &desk_state, .initial = &desk_initial, .state_bytes = sizeof desk_state}};

static const ev_entry *const desk_entries[] = {
    &clock_tick_entry,    &clock_wake_entry, &http_received_entry,  &http_refused_entry, &http_closed_entry,
    &signin_issuer_entry, &ui_opened_entry,  &ui_action_entry,      &ui_closed_entry,    &outcall_go_entry,
    &outcall_result_entry, &outcall_done_entry, &added_entry,       &chain_entry,        &link_entry,
    &due_entry,           &lost_entry,       &not_known_entry,      &http_send_entry,
    &ui_viewer_entry};
static const ev_catalog *const desk_libraries[] = {&clock_library, &http_library, &signin_library, &ui_library,
                                                   &outcall_library};
static const ev_catalog desk_catalog = {.name = "front.toy", .scope = 1, .entries = desk_entries,
                                        .entry_count = sizeof desk_entries / sizeof desk_entries[0],
                                        .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};
static const ev_subsystem front_subsystems[] = {
    {.name = "toy", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref front_inputs[] = {
    {.kind = JUDGETOY_TICK, .entry = &clock_tick_entry},
    {.kind = JUDGETOY_RECEIVED, .entry = &http_received_entry},
    {.kind = JUDGETOY_REFUSED, .entry = &http_refused_entry},  {.kind = JUDGETOY_CLOSED, .entry = &http_closed_entry},
    {.kind = JUDGETOY_ISSUER, .entry = &signin_issuer_entry},  {.kind = JUDGETOY_UI_OPENED, .entry = &ui_opened_entry},
    {.kind = JUDGETOY_UI_ACTION, .entry = &ui_action_entry},   {.kind = JUDGETOY_UI_CLOSED, .entry = &ui_closed_entry},
    {.kind = JUDGETOY_UI_VIEWER, .entry = &ui_viewer_entry}};
static const ev_kind_ref front_outlets[] = {{.kind = JUDGETOY_WAKE, .entry = &clock_wake_entry},
                                            {.kind = JUDGETOY_SEND, .entry = &http_send_entry},
                                            {.kind = JUDGETOY_RECEIVED, .entry = &http_received_entry}};

static const ev_system front_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0], .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0],
    .step_bytes = TOY_STEP_BYTES, .inbox_bytes = TOY_INBOX_BYTES, .inbox_inputs = TOY_INBOX_INPUTS};
static const ev_system *const toy_systems[] = {&front_system};
static const ev_application toy_application = {.name = "judgetoy", .systems = toy_systems, .system_count = 1};

const ev_application *judgetoy_application(void) {
    return &toy_application;
}

void judgetoy_process_began(void) {
    reads_the_log = true;
    handled_by_process = 0;
}

void judgetoy_app_reset(void) {
    numbers_given = 0;
    folds_run = 0;
    handled_by_process = 0;
    memset(&desk_state, 0, sizeof desk_state);
}

const evhost_config *judgetoy_hosting(void) {
    memset(&hosting, 0, sizeof hosting);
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

static void draw_number(core_buf_t *text, const char *name, uint64_t number) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_u64(text, number);
}

bool judgetoy_draw(const judgetoy_shown *seen, core_buf_t *text) {
    const judgetoy_view *view = seen->view;
    uint64_t crumbs = judgetoy_given.grows ? view->trips : 0;
    draw_number(text, "{\"count\":", view->count);
    draw_number(text, ",\"away\":", view->away);
    if (judgetoy_given.odd_screen) draw_number(text, ",\"handled\":", handled_by_process);
    if (view->due != 0) draw_number(text, ",\"due\":", view->due);
    if (judgetoy_given.counts_visits) draw_number(text, ",\"visits\":", seen->guests->came + *seen->served);
    if (judgetoy_given.shows_guests) draw_number(text, ",\"here\":", seen->guests->here);
    core_buf_put_str(text, core_str_from_cstr(",\"crumbs\":\""));
    for (uint64_t index = 0; index < crumbs && index < JUDGETOY_GROWTH_MOST; index++) core_buf_put_char(text, 'x');
    core_buf_put_str(text, core_str_from_cstr("\"}\n"));
    return !core_buf_overflow(text);
}
