#include <string.h>

#include "lib/drv/linelink/tests/kit.h"
#include "lib/mod/line/linebook/linebook.h"
#include "lib/sim/testfit/testfit.h"

uint16_t linelink_kit_refuse_kind;

static kit_log log_state;

unsigned char linelink_kit_byte(uint32_t from, uint64_t number, uint32_t index) {
    return testfit_low_u8((int64_t)(from * 97u + number * 7u + index * 13u + index / 251u));
}

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    void *dest = ev_reserve(out, KIT_OUT, head->len);
    (void)view;
    if (dest == NULL) return;
    memcpy(dest, payload, head->len);
    ev_commit(out);
}

static void on_news(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)payload;
    if (linelink_kit_refuse_kind != 0 && head->kind == linelink_kit_refuse_kind) testfit_sure(ev_reserve(out, KIT_IN, sizeof(line_text)) == NULL);
}

static void fold_in(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    line_text text;
    (void)head;
    memcpy(&text, payload, sizeof text);
    if (text.number != log->came[text.connection] + 1u) log->broken++;
    for (uint32_t index = 0; index < text.length; index++) {
        if (payload[sizeof text + index] != linelink_kit_byte(KIT_FROM_HELPER, text.number, index)) log->garbled++;
    }
    log->came[text.connection] = text.number;
    log->last_length = text.length;
}

static void fold_opened(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    line_opened opened;
    (void)head;
    memcpy(&opened, payload, sizeof opened);
    log->opened++;
    log->heard[opened.connection] = opened.heard;
    if (opened.heard < log->taken[opened.connection]) log->taken[opened.connection] = opened.heard;
}

static void fold_closed(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    line_closed closed;
    (void)head;
    memcpy(&closed, payload, sizeof closed);
    log->closed++;
    log->closed_reason = closed.reason;
    log->closed_connection = closed.connection;
}

static void fold_taken(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    line_taken taken;
    (void)head;
    memcpy(&taken, payload, sizeof taken);
    if (taken.number <= log->taken[taken.connection]) log->broken++;
    log->taken[taken.connection] = taken.number;
}

static void fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    line_refused refused;
    (void)head;
    memcpy(&refused, payload, sizeof refused);
    log->refusals++;
    log->refused_reason = refused.reason;
    log->refused_number = refused.number;
}

static const ev_field ask_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(line_text, number), .count = 1},
    {.name = "connection", .scalar = EV_U32, .offset = offsetof(line_text, connection), .count = 1},
    {.name = "length", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(line_text, length), .count = 1,
     .bounded = true, .low = 0, .high = LINE_TEXT_MOST},
    {.name = "form", .scalar = EV_U8, .offset = offsetof(line_text, form), .count = 1},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(line_text, spare_byte), .count = 1},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(line_text, spare_code), .count = 1},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(line_text, spare), .count = 1},
};

static const ev_entry ask_entry = {
    .name = "talk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_text), .fields = ask_fields,
    .field_count = sizeof ask_fields / sizeof ask_fields[0], .tail = EV_TAIL_TEXT, .tail_max_bytes = LINE_TEXT_MOST};

static const ev_emit ask_emits[] = {{.kind = KIT_OUT, .most = 1, .entry = &line_out_entry}};

static const ev_handler handlers[] = {
    {KIT_ASK, sizeof(line_text), &ask_entry, on_ask, ask_emits, 1},
    {KIT_OPENED, sizeof(line_opened), &line_opened_entry, on_news, NULL, 0},
    {KIT_IN, sizeof(line_text), &line_in_entry, on_news, NULL, 0},
    {KIT_CLOSED, sizeof(line_closed), &line_closed_entry, on_news, NULL, 0},
    {KIT_TAKEN, sizeof(line_taken), &line_taken_entry, on_news, NULL, 0},
    {KIT_REFUSED, sizeof(line_refused), &line_refused_entry, on_news, NULL, 0},
};

static const ev_fold folds[] = {
    {KIT_OPENED, sizeof(line_opened), &line_opened_entry, fold_opened},
    {KIT_IN, sizeof(line_text), &line_in_entry, fold_in},
    {KIT_CLOSED, sizeof(line_closed), &line_closed_entry, fold_closed},
    {KIT_TAKEN, sizeof(line_taken), &line_taken_entry, fold_taken},
    {KIT_REFUSED, sizeof(line_refused), &line_refused_entry, fold_refused},
};

static const ev_selector selectors[] = {{.name = "talk.log", .offset = 0, .bytes = sizeof(kit_log), .folds = folds,
                                         .fold_count = sizeof folds / sizeof folds[0]}};

static linebook_state book;

static const ev_module module = {
    .name = "talk.mod", .handlers = handlers, .handler_count = sizeof handlers / sizeof handlers[0],
    .selectors = selectors, .selector_count = 1, .state_bytes = sizeof(kit_log)};

static const ev_entry *const entries[] = {&ask_entry,         &line_opened_entry, &line_in_entry,     &line_out_entry,
                                          &line_closed_entry, &line_taken_entry,  &line_refused_entry};

static const ev_catalog *const libraries[] = {&line_library};

static const ev_catalog catalog = {
    .name = "host.talk", .scope = 1, .entries = entries, .entry_count = sizeof entries / sizeof entries[0],
    .libraries = libraries, .library_count = 1};

static const ev_instance instances[] = {
    {.module = &module, .state = &log_state, .state_bytes = sizeof log_state},
    {.module = &linebook_module, .state = &book, .state_bytes = sizeof book},
};

static const ev_subsystem subsystems[] = {{.name = "talk", .catalog = &catalog, .instances = instances, .instance_count = 2}};

static const ev_kind_ref inputs[] = {
    {KIT_ASK, &ask_entry},           {KIT_OPENED, &line_opened_entry}, {KIT_IN, &line_in_entry},
    {KIT_CLOSED, &line_closed_entry}, {KIT_TAKEN, &line_taken_entry},   {KIT_REFUSED, &line_refused_entry},
};

static const ev_system host_system = {
    .name = "host", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs,
    .input_count = sizeof inputs / sizeof inputs[0],
    .step_bytes = 40960, .inbox_bytes = 32768, .inbox_inputs = 2};

static const ev_system *const systems[] = {&host_system};

const ev_application linelink_kit_app = {.name = "talkapp", .systems = systems, .system_count = 1};

void linelink_kit_app_reset(void) {
    memset(&log_state, 0, sizeof log_state);
}

const kit_log *linelink_kit_log(void) {
    return &log_state;
}
