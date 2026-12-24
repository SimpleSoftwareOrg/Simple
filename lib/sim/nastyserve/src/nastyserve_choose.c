#include <string.h>

#include "lib/sim/nastyserve/src/nastyserve_internal.h"

enum {
    LATE_DRAWN_MS = 20000,
    WAIT_DRAWN_S = 600,
    ERROR_FIRST = 500,
    ERROR_LAST = 599,
    ERRORS_DRAWN = 5,
    MESSAGE_DRAWN_MS = 3600000
};

typedef struct value_rule {
    uint32_t least;
    uint32_t most;
    uint32_t drawn;
} value_rule;

static const value_rule VALUES[NASTYSERVE_KINDS] = {
    [NASTYSERVE_LATE] = {1, UINT32_MAX, LATE_DRAWN_MS},
    [NASTYSERVE_BUSY_WAIT] = {1, UINT32_MAX, WAIT_DRAWN_S},
    [NASTYSERVE_SERVER_ERROR] = {ERROR_FIRST, ERROR_LAST, ERRORS_DRAWN},
    [NASTYSERVE_CUT] = {1, UINT32_MAX, 0},
    [NASTYSERVE_EMPTY_LIST] = {1, UINT32_MAX, 0},
    [NASTYSERVE_MISSING_FIELD] = {1, UINT32_MAX, 0},
    [NASTYSERVE_OTHER_TYPE] = {1, UINT32_MAX, 0},
    [NASTYSERVE_LONG_TEXT] = {1, UINT32_MAX, 0},
    [NASTYSERVE_EDGE_NUMBER] = {1, UINT32_MAX, 0},
    [NASTYSERVE_FOREIGN_LETTERS] = {1, UINT32_MAX, 0},
    [NASTYSERVE_MESSAGE_LATE] = {1, UINT32_MAX, MESSAGE_DRAWN_MS},
    [NASTYSERVE_MESSAGE_TWICE] = {1, UINT32_MAX, MESSAGE_DRAWN_MS}};

static bool is_message(nastyserve_kind kind) {
    return kind >= NASTYSERVE_MESSAGE_LATE;
}

static bool same_text(const char *left, const char *right) {
    return core_str_eq(core_str_from_cstr(left), core_str_from_cstr(right));
}

static bool has_fake(const nastyserve_config *config, uint32_t count, const char *host) {
    for (uint32_t index = 0; index < count; index++) {
        if (same_text(config->fakes[index].host, host)) return true;
    }
    return false;
}

static bool fakes_fit(const nastyserve_config *config) {
    if (config->fake_count > NASTYSERVE_FAKES || (config->fakes == NULL && config->fake_count > 0)) return false;
    for (uint32_t index = 0; index < config->fake_count; index++) {
        const nastyserve_fake *fake = &config->fakes[index];
        if (core_str_from_cstr(fake->host).len == 0 || fake->serve == NULL || fake->knows == NULL) return false;
        if (has_fake(config, index, fake->host)) return false;
    }
    return true;
}

static bool same_turn(const nastyserve_order *left, const nastyserve_order *right) {
    if (left->number != right->number || is_message(left->kind) != is_message(right->kind)) return false;
    return same_text(left->host, right->host);
}

static bool order_fits(const nastyserve_config *config, uint32_t index) {
    const nastyserve_order *order = &config->orders[index];
    if (order->kind <= NASTYSERVE_GOOD || order->kind >= NASTYSERVE_KINDS || order->number == 0) return false;
    if (order->value != 0 && order->value < VALUES[order->kind].least) return false;
    if (order->value > VALUES[order->kind].most || !has_fake(config, config->fake_count, order->host)) return false;
    for (uint32_t before = 0; before < index; before++) {
        if (same_turn(&config->orders[before], order)) return false;
    }
    return true;
}

static bool orders_fit(const nastyserve_config *config) {
    if (config->order_count > NASTYSERVE_ORDERS || (config->orders == NULL && config->order_count > 0)) return false;
    for (uint32_t index = 0; index < config->order_count; index++) {
        if (!order_fits(config, index)) return false;
    }
    return true;
}

static bool shares_fit(const nastyserve_config *config) {
    uint64_t sums[2] = {0, 0};
    for (nastyserve_kind kind = NASTYSERVE_GOOD; kind < NASTYSERVE_KINDS; kind++) {
        sums[is_message(kind) ? 1 : 0] += config->share_ppm[kind];
    }
    return config->share_ppm[NASTYSERVE_GOOD] == 0 && sums[0] <= NASTYSERVE_MILLION && sums[1] <= NASTYSERVE_MILLION;
}

bool nastyserve_config_fits(const nastyserve_config *config) {
    return config->clock != NULL && fakes_fit(config) && orders_fit(config) && shares_fit(config);
}

static nastyserve_kind drawn_kind(const nastyserve *serve, bool message, uint64_t draw) {
    uint64_t end = 0;
    for (nastyserve_kind kind = NASTYSERVE_GOOD; kind < NASTYSERVE_KINDS; kind++) {
        if (is_message(kind) != message) continue;
        end += serve->config.share_ppm[kind];
        if (draw < end) return kind;
    }
    return NASTYSERVE_GOOD;
}

static const nastyserve_order *order_for(const nastyserve *serve, const nastyserve_turn *turn) {
    const char *host = serve->config.fakes[turn->fake].host;
    for (uint32_t index = 0; index < serve->config.order_count; index++) {
        const nastyserve_order *order = &serve->config.orders[index];
        if (order->number == turn->number && is_message(order->kind) == turn->message && same_text(order->host, host)) {
            return order;
        }
    }
    return NULL;
}

static simrng_t random_of(const nastyserve *serve, const nastyserve_turn *turn) {
    core_str_t host = core_str_from_cstr(serve->config.fakes[turn->fake].host);
    uint8_t digest[SHA256_BYTES] = {0};
    uint64_t label;
    simrng_t random;
    (void)sha256_of(host.ptr, host.len, digest);
    memcpy(&label, digest, sizeof label);
    simrng_split(&serve->random, label, &random);
    simrng_split(&random, turn->message ? 1 : 0, &random);
    simrng_split(&random, turn->number, &random);
    return random;
}

nastyserve_pick nastyserve_choose(const nastyserve *serve, const nastyserve_turn *turn) {
    const nastyserve_order *given = order_for(serve, turn);
    nastyserve_pick pick = {.random = random_of(serve, turn)};
    uint64_t draw = simrng_below(&pick.random, NASTYSERVE_MILLION);
    const value_rule *rule;
    pick.order = (nastyserve_order){.host = serve->config.fakes[turn->fake].host, .number = turn->number};
    pick.order.kind = given != NULL ? given->kind : drawn_kind(serve, turn->message, draw);
    if (given != NULL) pick.order.value = given->value;
    rule = &VALUES[pick.order.kind];
    if (pick.order.value == 0 && rule->drawn > 0) {
        pick.order.value = rule->least + (simrng_below(&pick.random, rule->drawn) & UINT32_MAX);
    }
    return pick;
}
