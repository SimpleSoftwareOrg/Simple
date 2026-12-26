#include "lib/sim/nastyserve/tests/nastyserve_kit.h"

#include <string.h>

#include "lib/fmt/jpull/jpull.h"

nastyserve nastykit_nasty;
simclock_t nastykit_clock;
nastykit_service nastykit_shop;
nastykit_service nastykit_bank;

const char NASTYKIT_ANSWER[] = "{\"order\":\"tea-1\",\"price\":1200,\"items\":[\"tea\",\"cake\"],\"state\":\"paid\"}";

const nastyserve_fake nastykit_fakes[2] = {
    {.host = NASTYKIT_SHOP, .serve = nastykit_serve, .knows = nastykit_knows, .context = &nastykit_shop, .once = true},
    {.host = NASTYKIT_BANK, .serve = nastykit_serve, .knows = nastykit_knows, .context = &nastykit_bank}};

static unsigned char room[NASTYKIT_ROOM];

https_outcome nastykit_serve(void *context, const https_exchange *call, https_reply *reply) {
    nastykit_service *service = context;
    core_str_t answer = service->echoes ? call->wire->body : service->answer;
    if (core_str_eq(call->wire->path, core_str_from_cstr("/orders/nobody"))) return HTTPS_UNREACHABLE;
    service->done++;
    reply->status = service->status;
    reply->exchanged = 1;
    if (service->outcome != HTTPS_ANSWERED) return service->outcome;
    if (answer.len > call->capacity) return HTTPS_TOO_LARGE;
    if (answer.len > 0) memmove(call->answer, answer.ptr, answer.len);
    reply->body_len = answer.len;
    return HTTPS_ANSWERED;
}

bool nastykit_knows(void *context, const https_wire *wire) {
    (void)context;
    return core_str_starts_with(wire->path, core_str_from_cstr("/orders"));
}

void nastykit_services_reset(void) {
    nastykit_shop = (nastykit_service){.answer = core_str_from_cstr(NASTYKIT_ANSWER), .status = 200};
    nastykit_bank = nastykit_shop;
}

nastyserve_config nastykit_config(const nastyserve_order *orders, uint32_t count) {
    return (nastyserve_config){.fakes = nastykit_fakes, .fake_count = 2, .orders = orders, .order_count = count,
                               .clock = &nastykit_clock, .seed = 7};
}

bool nastykit_open(const nastyserve_order *orders, uint32_t count) {
    nastyserve_config config = nastykit_config(orders, count);
    simclock_init(&nastykit_clock, NASTYKIT_START_MS);
    nastykit_services_reset();
    return nastyserve_init(&nastykit_nasty, &config);
}

static uint64_t now_ms(void) {
    ports_clock_t clock = simclock_port(&nastykit_clock);
    return clock.ops->now_ms(clock.ctx);
}

nastykit_got nastykit_send(const nastykit_ask *ask) {
    const size_t capacity = ask->capacity > 0 ? ask->capacity : sizeof room;
    const core_str_t body = core_str_from_cstr(ask->body);
    https_wire wire = {.method = core_str_from_cstr(ask->method), .host = core_str_from_cstr(ask->host),
                       .path = core_str_from_cstr(ask->path)};
    https_exchange call = {.wire = &wire, .deadline_ms = now_ms() + NASTYKIT_BUDGET_MS, .capacity = capacity,
                           .answer = room + sizeof room - capacity};
    nastykit_got got = {.outcome = HTTPS_ANSWERED};
    if (body.len > 0) memcpy(call.answer, body.ptr, body.len);
    wire.body = (core_str_t){.ptr = (const char *)call.answer, .len = body.len};
    got.outcome = nastyserve_serve(&nastykit_nasty, &call, &got.reply);
    got.body = (core_str_t){.ptr = (const char *)call.answer, .len = got.reply.body_len};
    return got;
}

nastykit_got nastykit_order(const char *body) {
    return nastykit_send(&(nastykit_ask){.method = "POST", .host = NASTYKIT_SHOP, .path = "/orders", .body = body});
}

nastykit_got nastykit_spoiled(nastyserve_kind kind, uint32_t value, const char *answer) {
    static nastyserve_order order;
    order = (nastyserve_order){.host = NASTYKIT_SHOP, .kind = kind, .number = 1, .value = value};
    if (!nastykit_open(&order, 1)) return (nastykit_got){.outcome = HTTPS_NO_SECRET};
    nastykit_shop.answer = core_str_from_cstr(answer);
    return nastykit_order("{}");
}

bool nastykit_body_is(const nastykit_got *got, const char *text) {
    return got->outcome == HTTPS_ANSWERED && core_str_eq(got->body, core_str_from_cstr(text));
}

bool nastykit_is_json(core_str_t text) {
    const jpull_limits_t limits = {.max_depth = JPULL_DEPTH_CAP, .max_string = SIZE_MAX, .skip_overlong = true};
    jpull_t pull;
    jpull_kind_t kind;
    if (!jpull_init(&pull, NULL, 0, &limits) || !jpull_feed(&pull, text, true)) return false;
    do {
        kind = jpull_next(&pull, NULL);
    } while (kind != JP_END && kind != JP_ERROR);
    return kind == JP_END;
}
