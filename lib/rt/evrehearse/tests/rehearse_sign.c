#include <stddef.h>
#include <string.h>

#include "lib/rt/evrehearse/tests/rehearse_sign.h"

#include "lib/rt/evreplay/tests/replay_app.h"

typedef struct sign_wake {
    uint64_t seconds;
} sign_wake;

typedef struct hall_state {
    uint64_t rows;
    uint64_t notice;
} hall_state;

static sign_state shop_initial;
static sign_state shop_state;
static hall_state signs_initial;
static hall_state signs_state;

static const ev_field row_fields[] = {{.name = "text", .scalar = EV_U64, .offset = offsetof(sign_row, text), .count = 1}};

static const ev_field verdict_fields[] = {
    {.name = "text", .scalar = EV_U64, .offset = offsetof(sign_verdict, text), .count = 1},
    {.name = "taken", .scalar = EV_U64, .offset = offsetof(sign_verdict, taken), .count = 1},
};

static const ev_field wake_fields[] = {
    {.name = "seconds", .scalar = EV_U64, .offset = offsetof(sign_wake, seconds), .count = 1},
};

static const ev_field paid_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(desk_reply, key), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(desk_reply, total), .count = 1},
};

static const ev_entry row_entry = {.name = "sign.row", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sign_row),
                                   .fields = row_fields, .field_count = 1};

static const ev_entry news_entry = {.name = "sign.news", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sign_row),
                                    .fields = row_fields, .field_count = 1};

static const ev_entry verdict_entry = {.name = "desk.verdict", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(sign_verdict), .fields = verdict_fields, .field_count = 2};

static const ev_entry paid_entry = {.name = "desk.paid", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_reply),
                                    .fields = paid_fields, .field_count = 2};

static const ev_entry wake_entry = {.name = "desk.wake", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sign_wake),
                                    .fields = wake_fields, .field_count = 1};

static void sign_emit(ev_out *out, uint16_t kind, const void *bytes, uint32_t len) {
    unsigned char *place = ev_reserve(out, kind, len);
    if (place == NULL) return;
    memcpy(place, bytes, len);
    ev_commit(out);
}

static const sign_state *sign_state_of(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(sign_state));
}

static bool sign_whole(const sign_state *state) {
    return state->taken != 0 && state->sent == state->text;
}

static void sign_declare(const sign_state *state, uint64_t text, ev_out *out) {
    sign_row row = {text};
    sign_wake wake = {text == SIGN_FAR ? 3600 : 1};
    if (sign_whole(state) && state->text != SIGN_WAKES) return;
    if (state->sent != state->text) sign_emit(out, SHOP_ROW, &row, sizeof row);
    if (text != SIGN_NO_WAKE) sign_emit(out, SHOP_WAKE, &wake, sizeof wake);
    wake.seconds++;
    if (text == SIGN_BY_WAKE || text == SIGN_BY_NEXT_WAKE) sign_emit(out, SHOP_WAKE, &wake, sizeof wake);
}

static uint64_t sign_first_text(uint64_t text) {
    if (text == SIGN_TWICE) return SIGN_DEAF;
    return text == SIGN_AGAIN ? SIGN_OLD : text;
}

static void shop_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const sign_state *state = sign_state_of(view);
    (void)head;
    (void)payload;
    if (state->text != SIGN_LATE && state->text != SIGN_MOVED) sign_declare(state, sign_first_text(state->text), out);
}

static void shop_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const sign_state *state = sign_state_of(view);
    desk_ask ask;
    desk_reply reply;
    sign_row news = {.text = SIGN_TELLS};
    memcpy(&ask, payload, sizeof ask);
    (void)head;
    sign_declare(state, state->text, out);
    reply = (desk_reply){.key = ask.key, .total = ask.amount};
    if (state->text == SIGN_WRONG) reply.total++;
    if (ask.mode == ASK_FORWARD && !sign_whole(state)) reply.total = -1;
    sign_emit(out, SHOP_REPLY, &reply, sizeof reply);
    if (state->text == SIGN_MOVED) sign_emit(out, SHOP_PAID, &reply, sizeof reply);
    if (state->text == SIGN_TELLS) sign_emit(out, SHOP_NEWS, &news, sizeof news);
}

static void shop_on_reply(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    if (sign_state_of(view)->text != SIGN_MOVED) sign_emit(out, SHOP_PAID, payload, head->len);
}

static void shop_on_verdict(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const sign_state *state = sign_state_of(view);
    sign_row row = {state->text};
    desk_reply reply = {.total = 1};
    (void)head;
    (void)payload;
    if (state->text == SIGN_PAYS) sign_emit(out, SHOP_PAID, &reply, sizeof reply);
    if (state->text == SIGN_ENDLESS) sign_emit(out, SHOP_ROW, &row, sizeof row);
}

static void shop_pay_when(const ev_view *view, sign_text text, ev_out *out) {
    desk_reply reply = {.total = 1};
    if (sign_state_of(view)->text == text) sign_emit(out, SHOP_PAID, &reply, sizeof reply);
}

static void shop_on_row(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)head;
    (void)payload;
    shop_pay_when(view, SIGN_BY_ROW, out);
}

static void shop_on_wake(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    sign_wake wake;
    (void)head;
    memcpy(&wake, payload, sizeof wake);
    shop_pay_when(view, wake.seconds == 1 ? SIGN_BY_WAKE : SIGN_BY_NEXT_WAKE, out);
}

static void shop_fold_row(void *into, const ev_head *head, const unsigned char *payload) {
    sign_state *state = into;
    (void)head;
    memcpy(&state->sent, payload, sizeof state->sent);
    state->taken = 0;
}

static void shop_fold_verdict(void *into, const ev_head *head, const unsigned char *payload) {
    sign_state *state = into;
    sign_verdict verdict;
    (void)head;
    memcpy(&verdict, payload, sizeof verdict);
    if (verdict.text == state->sent) state->taken = verdict.taken;
}

static void hall_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const hall_state *state = ev_view_state(view, 0, sizeof(hall_state));
    sign_verdict verdict = {.text = 0, .taken = 1};
    sign_row row = {.text = SIGN_OLD};
    (void)head;
    (void)payload;
    if (state->notice == 0) return;
    sign_emit(out, HALL_VERDICT, &verdict, sizeof verdict);
    sign_emit(out, HALL_ROW, &row, sizeof row);
}

static void hall_on_row(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    sign_row row;
    sign_verdict verdict;
    (void)view;
    (void)head;
    memcpy(&row, payload, sizeof row);
    if (row.text == SIGN_DEAF) return;
    verdict = (sign_verdict){.text = row.text, .taken = row.text == SIGN_NOT_TAKEN ? 0 : 1};
    if (row.text == SIGN_BROKEN) {
        unsigned char *left_open = ev_reserve(out, HALL_ROW, sizeof row);
        if (left_open != NULL) *left_open = 0;
        return;
    }
    sign_emit(out, HALL_VERDICT, &verdict, sizeof verdict);
}

static void hall_fold_row(void *into, const ev_head *head, const unsigned char *payload) {
    hall_state *state = into;
    (void)head;
    (void)payload;
    state->rows++;
}

static const ev_emit shop_emits[] = {
    {.kind = SHOP_ROW, .most = 1, .entry = &row_entry},
    {.kind = SHOP_WAKE, .most = 2, .entry = &wake_entry},
    {.kind = SHOP_REPLY, .most = 1, .entry = &evreplay_desk_reply_entry},
    {.kind = SHOP_PAID, .most = 1, .entry = &paid_entry},
    {.kind = SHOP_NEWS, .most = 1, .entry = &news_entry},
};

static const ev_emit reply_emits[] = {{.kind = SHOP_PAID, .most = 1, .entry = &paid_entry}};

static const ev_emit hall_emits[] = {{.kind = HALL_VERDICT, .most = 1, .entry = &verdict_entry},
                                     {.kind = HALL_ROW, .most = 1, .entry = &row_entry}};

static const ev_handler shop_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = shop_on_started,
     .emits = shop_emits, .emit_count = 2},
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .handle = shop_on_ask, .emits = shop_emits,
     .emit_count = 5},
    {.kind = SHOP_REPLY, .least = sizeof(desk_reply), .entry = &evreplay_desk_reply_entry, .handle = shop_on_reply,
     .emits = reply_emits, .emit_count = 1},
    {.kind = SHOP_VERDICT, .least = sizeof(sign_verdict), .entry = &verdict_entry, .handle = shop_on_verdict, .emits = shop_emits,
     .emit_count = 4},
    {.kind = SHOP_ROW, .least = sizeof(sign_row), .entry = &row_entry, .handle = shop_on_row, .emits = reply_emits, .emit_count = 1},
    {.kind = SHOP_WAKE, .least = sizeof(sign_wake), .entry = &wake_entry, .handle = shop_on_wake, .emits = reply_emits,
     .emit_count = 1},
};

static const ev_handler hall_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = hall_on_started,
     .emits = hall_emits, .emit_count = 2},
    {.kind = HALL_ROW, .least = sizeof(sign_row), .entry = &row_entry, .handle = hall_on_row, .emits = hall_emits, .emit_count = 1},
};

static const ev_fold shop_folds[] = {
    {.kind = SHOP_ROW, .least = sizeof(sign_row), .entry = &row_entry, .fold = shop_fold_row},
    {.kind = SHOP_VERDICT, .least = sizeof(sign_verdict), .entry = &verdict_entry, .fold = shop_fold_verdict},
};

static const ev_fold hall_folds[] = {{.kind = HALL_ROW, .least = sizeof(sign_row), .entry = &row_entry, .fold = hall_fold_row},
                                     {.kind = HALL_NEWS, .least = sizeof(sign_row), .entry = &news_entry, .fold = hall_fold_row}};

static const ev_selector shop_selectors[] = {
    {.name = "desk.sign", .offset = 0, .bytes = sizeof(sign_state), .folds = shop_folds, .fold_count = 2},
};

static const ev_selector hall_selectors[] = {
    {.name = "sign.rows", .offset = 0, .bytes = sizeof(hall_state), .folds = hall_folds, .fold_count = 2},
};

static const ev_read shop_reads[] = {{.selector = "desk.sign", .bytes = sizeof(sign_state)}};

static const ev_read hall_reads[] = {{.selector = "sign.rows", .bytes = sizeof(hall_state)}};

static const ev_module shop_module = {.name = "desk.shop", .handlers = shop_handlers, .handler_count = 6, .reads = shop_reads,
                                      .read_count = 1, .selectors = shop_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(sign_state)};

static const ev_module hall_module = {.name = "sign.hall", .handlers = hall_handlers, .handler_count = 2, .reads = hall_reads, .read_count = 1,
                                      .selectors = hall_selectors, .selector_count = 1, .state_bytes = sizeof(hall_state)};

static const ev_entry *const desk_entries[] = {&evreplay_desk_ask_entry, &evreplay_desk_reply_entry, &wake_entry, &paid_entry,
                                               &verdict_entry};

static const ev_entry *const row_entries[] = {&row_entry, &news_entry};

static const ev_entry *const answer_entries[] = {&verdict_entry};

static const ev_catalog desk_catalog = {.name = "shop.desk", .scope = 1, .entries = desk_entries, .entry_count = 5};

static const ev_catalog shop_foreign = {.name = "shop.foreign", .scope = EV_SCOPE_FOREIGN, .entries = row_entries, .entry_count = 2};

static const ev_catalog hall_foreign = {.name = "hall.foreign", .scope = EV_SCOPE_FOREIGN, .entries = answer_entries, .entry_count = 1};

static const ev_catalog sign_catalog = {.name = "hall.sign", .scope = 1, .entries = row_entries, .entry_count = 2};

static const ev_instance shop_instances[] = {
    {.module = &shop_module, .state = &shop_state, .state_bytes = sizeof(sign_state), .initial = &shop_initial},
};

static const ev_instance hall_instances[] = {{.module = &hall_module, .state = &signs_state, .state_bytes = sizeof(hall_state), .initial = &signs_initial}};

static const ev_subsystem shop_parts[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = shop_instances, .instance_count = 1},
};

static const ev_subsystem hall_parts[] = {
    {.name = "sign", .catalog = &sign_catalog, .instances = hall_instances, .instance_count = 1},
};

static const ev_kind_ref shop_inputs[] = {{.kind = DESK_ASK, .entry = &evreplay_desk_ask_entry}};

static const ev_kind_ref shop_outlets[] = {{.kind = SHOP_REPLY, .entry = &evreplay_desk_reply_entry},
                                           {.kind = SHOP_WAKE, .entry = &wake_entry},
                                           {.kind = SHOP_PAID, .entry = &paid_entry}};

static const ev_system shop_system = {.name = "shop", .subsystems = shop_parts, .subsystem_count = 1, .foreign = &shop_foreign,
                                      .inputs = shop_inputs, .input_count = 1, .outlets = shop_outlets, .outlet_count = 3,
                                      .step_bytes = APP_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system hall_system = {.name = "hall", .subsystems = hall_parts, .subsystem_count = 1, .foreign = &hall_foreign,
                                      .step_bytes = APP_STEP_BYTES};

static const ev_system *const sign_systems[] = {&shop_system, &hall_system};

static const ev_route sign_routes[] = {
    {.from = SHOP, .from_kind = SHOP_ROW, .into = HALL, .into_kind = HALL_ROW, .entry = &row_entry},
    {.from = HALL, .from_kind = HALL_VERDICT, .into = SHOP, .into_kind = SHOP_VERDICT, .entry = &verdict_entry},
    {.from = HALL, .from_kind = HALL_ROW, .into = SHOP, .into_kind = SHOP_ROW, .entry = &row_entry},
    {.from = SHOP, .from_kind = SHOP_NEWS, .into = HALL, .into_kind = HALL_NEWS, .entry = &news_entry},
};

const ev_application rehearse_sign_app = {.name = "signs", .systems = sign_systems, .system_count = 2, .routes = sign_routes,
                                          .route_count = 4};

const evrehearse_kind rehearse_sign_kinds[SIGN_FRESH_KINDS] = {
    {SHOP, SHOP_ROW, EVREHEARSE_ASKS},      {HALL, HALL_ROW, EVREHEARSE_FRESH},   {HALL, HALL_VERDICT, EVREHEARSE_FRESH},
    {SHOP, SHOP_VERDICT, EVREHEARSE_FRESH}, {SHOP, SHOP_WAKE, EVREHEARSE_BESIDE},
};

void rehearse_sign_set(sign_text text) {
    shop_initial = (sign_state){.text = text == SIGN_NOTICE ? SIGN_OLD : text};
    signs_initial = (hall_state){.notice = text == SIGN_NOTICE ? 1 : 0};
}
