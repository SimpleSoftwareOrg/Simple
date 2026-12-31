#include "lib/sim/testfit/testfit.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

#include <string.h>

#include "systems/money/money/ask_money/src/ask_money_glue.h"

enum {
    AREA_BYTES = 262144,
    JOURNAL_BYTES = 1048576,
    SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = MONEY_ANSWERED_MONEY_BYTES + MONEY_ANSWERED_TEXT_MAX + 16
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_money_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(ask_money_scratch)];
static money_venue_state venue_state;
static money_sales_shared_state sales_state;
static costs_state costs_instance_state;
static forecast_state forecast_instance_state;
static const money_venue_venue owned_venue = {
    .people = {.person = {{.number = BENCH_OWNER, .active = 1, .name = "Olga Owner", .email = "owner@example.org"}},
               .n_people = 1},
    .owners = {.held = 1, .count = 1, .length = {17}, .email = {"owner@example.org"}}};
static const forecast_nights empty_forecasts;
static const money_sales_shared_sales empty_sales;
static const costs_book empty_costs;
static evtest_kit kit;

static const ev_instance shared[] = {
    {.module = &money_venue_module, .state = &venue_state, .state_bytes = sizeof venue_state},
    {.module = &money_sales_shared_module, .state = &sales_state, .state_bytes = sizeof sales_state},
};

static const ev_instance instances[] = {
    {.module = &ask_money_module},
    {.module = &costs_module, .state = &costs_instance_state, .state_bytes = sizeof costs_instance_state},
    {.module = &forecast_module, .state = &forecast_instance_state, .state_bytes = sizeof forecast_instance_state},
};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances,
                                       .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {MONEY_CALL_ASKED, &call_asked_entry},
};

static const char internal_failure[] = "the money data is not available.";

bool ask_money_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &money_foreign,
                            .shared = shared, .shared_count = 2, .module = "money.ask_money", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ask_money_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = ask_money_bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    if (evtest_kit_preset(&kit, "money.venue", &owned_venue, sizeof owned_venue) != EVTEST_OK) return false;
    memset(&costs_instance_state, 0, sizeof costs_instance_state);
    memset(&sales_state, 0, sizeof sales_state);
    return evtest_kit_preset(&kit, "money.forecast", &empty_forecasts, sizeof empty_forecasts) == EVTEST_OK;
}

evtest_kit *ask_money_bench_kit(void) {
    return &kit;
}

const money_venue_venue *ask_money_bench_venue(void) {
    return &venue_state.venue;
}

const costs_book *ask_money_bench_costs(void) {
    return &costs_instance_state.book;
}

void ask_money_bench_took(const char *date) {
    money_sales_shared_sales *sales = &sales_state.sales;
    if (sales->n_nights >= MONEY_SALES_SHARED_NIGHTS_CAP) return;
    sales->nights[sales->n_nights].night = ask_money_bench_night(date);
    sales->n_nights++;
}

const forecast_nights *bench_forecasts(void) {
    return &forecast_instance_state.nights;
}

evtest_rc ask_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 900, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

call_request ask_money_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = BENCH_OWNER, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

static evtest_event bench_event_of(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = MONEY_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return event;
}

evtest_rc ask_money_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event;
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    event = bench_event_of(call, tail, tail_bytes, stored);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_money_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = testfit_u32(strlen(arguments));
    call_request call = ask_money_bench_call(tool, length);
    return ask_money_bench_send(&call, arguments, length, false);
}

evtest_rc ask_money_bench_step(uint16_t tool, const char *arguments, int64_t time_us) {
    uint32_t length = testfit_u32(strlen(arguments));
    call_request call = ask_money_bench_call(tool, length);
    evtest_event event = bench_event_of(&call, arguments, length, true);
    event.time_us = time_us;
    return evtest_kit_step(&kit, &event);
}

uint32_t ask_money_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t ask_money_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool ask_money_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

bool bench_answered_is(uint16_t tool, const char *arguments, const money_answered_money *answered, const char *text) {
    money_answered_money fixed = *answered;
    uint32_t length = testfit_u32(strlen(text));
    evtest_expect want = {.kind = MONEY_ANSWERED_MONEY, .len = MONEY_ANSWERED_MONEY_BYTES + length, .payload = expected};
    if (ask_money_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = ask_money_bench_call(tool, testfit_u32(strlen(arguments)));
    fixed.text_bytes = testfit_u16(length);
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool ask_money_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    money_answered_money answered = {.outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    return bench_answered_is(tool, arguments, &answered, text);
}

bool bench_broken(uint16_t tool, const char *arguments) {
    money_answered_money answered = {.outcome = MONEY_OUTCOME_BROKEN};
    return bench_answered_is(tool, arguments, &answered, internal_failure);
}

bool bench_read_is(uint16_t tool, const char *arguments, const money_answered_money *answered) {
    return bench_answered_is(tool, arguments, answered, "");
}

bool bench_night_is(const char *arguments, int32_t night) {
    money_answered_money answered = {.outcome = MONEY_OUTCOME_READ, .night = night};
    return bench_read_is(MONEY_TOOL_GET_NIGHT_INCOME, arguments, &answered);
}

bool bench_range_is(const char *arguments, int32_t first_night, int32_t last_night, uint16_t offset) {
    money_answered_money answered = {.outcome = MONEY_OUTCOME_READ, .first_night = first_night,
                                     .last_night = last_night, .offset = offset};
    return bench_read_is(MONEY_TOOL_LIST_INCOME, arguments, &answered);
}

bool ask_money_bench_put_is(const char *arguments, const money_forecast_put *put) {
    money_forecast_put fixed = *put;
    evtest_expect want = {.kind = MONEY_FORECAST_PUT, .len = MONEY_FORECAST_PUT_BYTES, .payload = expected};
    if (ask_money_bench_ask(MONEY_TOOL_SET_NIGHT_FORECAST, arguments) != EVTEST_OK) return false;
    fixed.call = ask_money_bench_call(MONEY_TOOL_SET_NIGHT_FORECAST, testfit_u32(strlen(arguments)));
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    return evtest_only_output(&kit.bench, &want);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return direct_scratch_area;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch};

void ask_money_bench_direct(const bench_scene *scene, const call_request *call, bench_book *book) {
    const ev_view_read reads[3] = {{.state = scene->venue == NULL ? &owned_venue : scene->venue,
                                    .bytes = sizeof owned_venue},
                                   {.state = &empty_costs, .bytes = sizeof empty_costs},
                                   {.state = &empty_sales, .bytes = sizeof empty_sales}};
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 3u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.ops = &direct_out_ops, .host = book};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = MONEY_CALL_ASKED, .seq = 1, .time_us = 1};
    bool without_state = book->without_state;
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    ask_money_on_call_asked(&view, &head, call, &out);
}
