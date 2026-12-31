#include "lib/base/core/narrow.h"
#include "lib/sim/nastyserve/nastyserve.h"

#include <string.h>

#include "lib/sim/nastyserve/src/nastyserve_internal.h"

enum { STATUS_BUSY = 429, STATUS_REFUSED_FIRST = 400 };

bool nastyserve_init(nastyserve *serve, const nastyserve_config *config) {
    if (serve == NULL) return false;
    memset(serve, 0, sizeof *serve);
    if (config == NULL || !nastyserve_config_fits(config)) return false;
    serve->config = *config;
    simrng_seed(&serve->random, config->seed);
    return true;
}

static uint32_t fake_of(const nastyserve *serve, core_str_t host) {
    uint32_t index = 0;
    while (index < serve->config.fake_count && !core_str_eq(core_str_from_cstr(serve->config.fakes[index].host), host)) {
        index++;
    }
    return index;
}

static uint64_t now_of(const nastyserve *serve) {
    ports_clock_t clock = simclock_port(serve->config.clock);
    return clock.ops->now_ms(clock.ctx);
}

static void note(nastyserve *serve, const nastyserve_order *order) {
    if (serve->counts.spoiled < NASTYSERVE_LOG) serve->log[serve->counts.spoiled] = *order;
    serve->counts.spoiled++;
}

static https_outcome not_answered(nastyserve *serve, const nastyserve_asked *asked) {
    if (serve->counts.unknown == 0) memcpy(serve->unknown, asked->work.name, sizeof serve->unknown);
    serve->counts.unknown++;
    *asked->reply = (https_reply){.exchanged = 0};
    return HTTPS_UNREACHABLE;
}

static uint64_t room_of(const nastyserve *serve, const https_exchange *call) {
    uint64_t now = now_of(serve);
    return call->deadline_ms > now ? call->deadline_ms - now : 0;
}

static bool wait_for(const nastyserve *serve, const https_exchange *call, uint64_t delay_ms) {
    uint64_t room = room_of(serve, call);
    simclock_advance(serve->config.clock, delay_ms < room ? delay_ms : room);
    return delay_ms <= room;
}

static https_outcome gone(https_reply *reply, https_outcome outcome) {
    *reply = (https_reply){.exchanged = 1};
    return outcome;
}

static bool instead(const nastyserve_order *order, https_reply *reply, https_outcome *outcome) {
    *outcome = HTTPS_ANSWERED;
    switch (order->kind) {
        case NASTYSERVE_NOT_REACHED:
            *reply = (https_reply){.exchanged = 0};
            *outcome = HTTPS_UNREACHABLE;
            return true;
        case NASTYSERVE_BUSY:
        case NASTYSERVE_BUSY_WAIT:
            *reply = (https_reply){.status = STATUS_BUSY, .exchanged = 1, .retry_after_s = order->value};
            return true;
        case NASTYSERVE_SERVER_ERROR: {
            uint16_t status = 0;
            if (!core_narrow_u16(order->value, &status)) return false;
            *reply = (https_reply){.status = status, .exchanged = 1};
            return true;
        }
        default: return false;
    }
}

static bool carried_out(https_outcome outcome, const https_reply *reply) {
    return outcome == HTTPS_ANSWERED ? reply->status < STATUS_REFUSED_FIRST : reply->exchanged != 0;
}

static bool strange(const nastyserve_asked *asked, https_outcome outcome, nastyserve_pick *pick) {
    nastyserve_body body = {.bytes = (char *)asked->call->answer, .len = asked->reply->body_len,
                            .capacity = asked->call->capacity};
    if (outcome != HTTPS_ANSWERED || body.len > body.capacity || !nastyserve_strange(&body, pick)) return false;
    asked->reply->body_len = body.len;
    return true;
}

static https_outcome spoil(nastyserve *serve, const nastyserve_asked *asked, nastyserve_pick *pick,
                           https_outcome outcome) {
    switch (pick->order.kind) {
        case NASTYSERVE_GOOD: return outcome;
        case NASTYSERVE_LATE:
            note(serve, &pick->order);
            return wait_for(serve, asked->call, pick->order.value) ? outcome : gone(asked->reply, HTTPS_TIMEOUT);
        case NASTYSERVE_LOST:
            note(serve, &pick->order);
            simclock_advance(serve->config.clock, room_of(serve, asked->call));
            return gone(asked->reply, HTTPS_TIMEOUT);
        case NASTYSERVE_TOO_LARGE: note(serve, &pick->order); return gone(asked->reply, HTTPS_TOO_LARGE);
        default:
            if (strange(asked, outcome, pick)) note(serve, &pick->order);
            else serve->counts.passed_over++;
            return outcome;
    }
}

static https_outcome exchange(nastyserve *serve, const nastyserve_asked *asked) {
    const uint32_t index = asked->work.fake;
    const nastyserve_fake *fake = &serve->config.fakes[index];
    nastyserve_pick pick;
    https_outcome outcome;
    serve->counts.exchanges++;
    serve->exchanges[index]++;
    pick = nastyserve_choose(serve, &(nastyserve_turn){.fake = index, .number = serve->exchanges[index]});
    if (instead(&pick.order, asked->reply, &outcome)) {
        note(serve, &pick.order);
        return outcome;
    }
    outcome = fake->serve(fake->context, asked->call, asked->reply);
    if (outcome == HTTPS_UNREACHABLE && asked->reply->exchanged == 0) return not_answered(serve, asked);
    if (carried_out(outcome, asked->reply)) nastyserve_work_keep(serve, &asked->work);
    return spoil(serve, asked, &pick, outcome);
}

static bool is_known(const nastyserve *serve, uint32_t index, const https_wire *wire) {
    const nastyserve_fake *fake;
    if (index == serve->config.fake_count) return false;
    fake = &serve->config.fakes[index];
    return fake->knows(fake->context, wire);
}

https_outcome nastyserve_serve(void *context, const https_exchange *call, https_reply *reply) {
    nastyserve *serve = context;
    nastyserve_asked asked = {.call = call, .reply = reply, .work = {.fake = fake_of(serve, call->wire->host)}};
    nastyserve_work_name(&asked.work, call->wire);
    if (!is_known(serve, asked.work.fake, call->wire)) return not_answered(serve, &asked);
    return exchange(serve, &asked);
}

bool nastyserve_message(nastyserve *serve, core_str_t host, nastyserve_delivery *delivery) {
    uint32_t fake = fake_of(serve, host);
    nastyserve_pick pick;
    uint64_t now;
    if (fake == serve->config.fake_count) return false;
    now = now_of(serve);
    serve->counts.messages++;
    serve->messages[fake]++;
    pick = nastyserve_choose(serve, &(nastyserve_turn){.fake = fake, .number = serve->messages[fake], .message = true});
    *delivery = (nastyserve_delivery){.at_ms = {now, 0}, .times = 1};
    if (pick.order.kind == NASTYSERVE_GOOD) return true;
    note(serve, &pick.order);
    if (pick.order.kind == NASTYSERVE_MESSAGE_TWICE) delivery->times = sizeof delivery->at_ms / sizeof delivery->at_ms[0];
    delivery->at_ms[delivery->times - 1u] = now + pick.order.value;
    return true;
}

const char *nastyserve_unknown(const nastyserve *serve) {
    return serve->counts.unknown == 0 ? NULL : serve->unknown;
}

const nastyserve_order *nastyserve_log_at(const nastyserve *serve, uint32_t index) {
    return index < NASTYSERVE_LOG && index < serve->counts.spoiled ? &serve->log[index] : NULL;
}

bool nastyserve_keeps_json(nastyserve_kind kind) {
    return kind >= NASTYSERVE_EMPTY_LIST && kind <= NASTYSERVE_FOREIGN_LETTERS;
}
