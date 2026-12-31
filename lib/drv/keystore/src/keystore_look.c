#include <string.h>

#include "lib/drv/keystore/src/keystore_internal.h"

static const uint32_t KEYSTORE_PAUSE_FACTOR = 2u;

static uint64_t past(uint64_t now, uint32_t wait_ms) { return now + wait_ms; }

static void look_start(keystore *store, uint64_t now) {
    const keystore_clockwork *clockwork = &store->clockwork;
    keystore_job job = {.stage = KEYSTORE_ASK_SEAL, .looks = true, .deadline_ms = past(now, KEYSTORE_LOOK_LIMIT_MS)};
    job.with_keys = clockwork->keys_due || store->now.state != KEYSTORE_IS_OPEN || now >= clockwork->keys_ms;
    keystore_job_start(store, &job);
}

static bool same_picture(const keystore_news *one, const keystore_news *other) {
    if (one->state != other->state) return false;
    for (size_t index = 0; index < KEYSTORE_KEYS; index++) {
        if (one->keys[index].held != other->keys[index].held || one->keys[index].version != other->keys[index].version) return false;
    }
    return true;
}

static uint32_t keys_pause(const keystore *store) {
    for (size_t row = 0; row < store->config.rule_count; row++) {
        if (store->seen[row].held != KEYSTORE_KEY_THERE) return KEYSTORE_WANTED_EVERY_MS;
    }
    return KEYSTORE_KEYS_EVERY_MS;
}

static void picture_open(keystore *store, uint64_t now) {
    store->clockwork.rest_ms = 0;
    store->now.state = KEYSTORE_IS_OPEN;
    if (!store->job.with_keys) return;
    memset(store->now.keys, 0, sizeof store->now.keys);
    for (size_t row = 0; row < store->config.rule_count; row++) {
        store->now.keys[store->config.rules[row].number - 1u] = store->seen[row];
    }
    store->clockwork.keys_due = false;
    store->clockwork.keys_ms = past(now, keys_pause(store));
}

static void picture_shut(keystore *store, keystore_state state) {
    memset(store->now.keys, 0, sizeof store->now.keys);
    memset(store->seen, 0, sizeof store->seen);
    store->clockwork.keys_due = true;
    store->now.state = state;
}

static bool no_answer(keystore_rc result) { return result == KEYSTORE_UNREACHABLE || result == KEYSTORE_BAD_ANSWER; }

bool keystore_is_gone(keystore *store, keystore_rc result, uint64_t now) {
    keystore_clockwork *clockwork = &store->clockwork;
    if (!no_answer(result)) {
        clockwork->silent = false;
        return false;
    }
    if (!clockwork->silent) clockwork->silent_ms = now;
    clockwork->silent = true;
    return now - clockwork->silent_ms >= KEYSTORE_AWAY_MS;
}

void keystore_goes_away(keystore *store) {
    picture_shut(store, KEYSTORE_IS_AWAY);
    if (!same_picture(&store->now, &store->told)) store->clockwork.dirty = true;
}

static void picture_of(keystore *store, keystore_rc result, uint64_t now) {
    if (result == KEYSTORE_OK) picture_open(store, now);
    else if (result == KEYSTORE_LOCKED) picture_shut(store, KEYSTORE_IS_LOCKED);
    else picture_shut(store, result == KEYSTORE_REFUSED ? KEYSTORE_REFUSES_US : KEYSTORE_IS_AWAY);
    if (result == KEYSTORE_LOCKED) store->clockwork.rest_ms = 0;
}

static void look_settle(keystore *store, uint64_t now) {
    keystore_clockwork *clockwork = &store->clockwork;
    keystore_rc result = store->job.ended;
    if (!keystore_is_gone(store, result, now) && no_answer(result)) {
        clockwork->look_ms = past(now, KEYSTORE_SOON_MS);
        return;
    }
    picture_of(store, result, now);
    clockwork->look_ms = past(now, result == KEYSTORE_OK ? KEYSTORE_OPEN_EVERY_MS : KEYSTORE_SHUT_EVERY_MS);
    if (clockwork->owed || !same_picture(&store->now, &store->told)) clockwork->dirty = true;
    clockwork->owed = false;
}

static void tell(keystore *store) {
    const keystore_events *events = &store->config.events;
    evhost_input input = {.system = events->system, .kind = events->kind, .payload = store->event};
    ports_wall_time_t wall = {0, 0};
    if (!store->clockwork.dirty || drv_inlet_holding(&store->inlet)) return;
    if (store->config.wall.ops->now_utc(store->config.wall.ctx, &wall) != PORTS_WALL_OK) wall.sec = 0;
    store->now.at_utc = wall.sec;
    input.len = events->write(&store->now, store->event, sizeof store->event);
    store->told = store->now;
    store->clockwork.dirty = false;
    if (input.len > 0 && input.len <= sizeof store->event) drv_inlet_give(&store->inlet, &input);
}

static void look_go_on(keystore *store, uint64_t now) {
    keystore_stage before = store->job.stage;
    uint32_t row = store->job.row;
    bool waits = true;
    if (now >= store->job.deadline_ms) {
        store->clockwork.rest_ms = past(now, KEYSTORE_REST_MS);
        keystore_job_end(store, KEYSTORE_UNREACHABLE);
        waits = false;
    } else {
        store->job.steps = 0;
        waits = keystore_job_run(store);
    }
    if (!waits) look_settle(store, now);
    if (store->job.stage != before || store->job.row != row) store->clockwork.pause_ms = 1;
    else if (store->clockwork.pause_ms < KEYSTORE_PAUSE_MOST_MS) store->clockwork.pause_ms *= KEYSTORE_PAUSE_FACTOR;
}

static void turn(void *self, const drv_turn *now_turn) {
    keystore *store = self;
    uint64_t now;
    (void)now_turn;
    if (store->config.rule_count == 0) return;
    now = keystore_now(store);
    drv_inlet_give_again(&store->inlet);
    if (store->job.stage == KEYSTORE_IDLE && now >= store->clockwork.look_ms) {
        look_start(store, now);
        if (store->job.stage == KEYSTORE_IDLE) look_settle(store, now);
    }
    if (store->job.stage != KEYSTORE_IDLE) look_go_on(store, now);
    tell(store);
}

static bool take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static bool busy(const void *self) {
    const keystore *store = self;
    return drv_inlet_holding(&store->inlet);
}

static uint32_t idle_ms(const void *self) {
    const keystore *store = self;
    uint64_t now;
    uint64_t wait_ms;
    if (store->config.rule_count == 0) return UINT32_MAX;
    if (store->clockwork.dirty || drv_inlet_holding(&store->inlet)) return 0;
    if (store->job.stage != KEYSTORE_IDLE) return store->clockwork.pause_ms;
    now = keystore_now(store);
    if (now >= store->clockwork.look_ms) return 0;
    wait_ms = store->clockwork.look_ms - now;
    return wait_ms > UINT32_MAX ? UINT32_MAX : wait_ms & UINT32_MAX;
}

static const drv_ops keystore_ops = {.take = take, .idle_ms = idle_ms, .turn = turn, .busy = busy};

drv keystore_driver(keystore *store) {
    return (drv){.self = store, .ops = &keystore_ops, .inlet = &store->inlet};
}
