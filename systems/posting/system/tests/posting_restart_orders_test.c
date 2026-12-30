#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { ORDERS_BOT = 1, ORDERS_CAN_BOTH = 3, ORDERS_STEPS = 40, ORDERS_SEEDS = 20, ORDERS_ENDS = 16, ORDERS_ACTIONS = 21 };
enum { ORDERS_LIMIT_S = 120, ORDERS_JUMP_S = 200 };

typedef struct orders_world {
    uint64_t random;
    uint32_t calls;
    uint32_t online;
    uint32_t windows;
    uint32_t sent;
    uint32_t twice;
    uint32_t silent;
    uint32_t wrong;
    uint32_t held;
    uint32_t by_hand;
    uint32_t untold;
    uint32_t told;
    uint32_t moved;
    bool is_out;
    bool is_off;
    bool is_quiet;
    bool reserved[5];
} orders_world;

static const char ORDERS_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
static const char ORDERS_BUSY[] = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 5\",\"parameters\":{\"retry_after\":5}}";
static orders_world orders;

static uint32_t orders_below(uint32_t limit) {
    orders.random ^= orders.random << 13;
    orders.random ^= orders.random >> 7;
    orders.random ^= orders.random << 17;
    return (uint32_t)((orders.random >> 11) % limit);
}

static const publications_record *orders_record(void) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    if (!publications_key(approval_kit_post()->post_id, 1u, ORDERS_BOT, pub_id)) return NULL;
    return publications_by_id(posting_bench_pubs(approval_kit_bench()), pub_id);
}

static int64_t orders_now(void) {
    ports_wall_time_t wall = {0};
    (void)simclock_wall_now(&approval_kit_bench()->clock, &wall);
    return wall.sec;
}

static bool orders_is_late(void) {
    const publications_record *record = orders_record();
    return record != NULL && posting_missed_is_late(record->due_utc, orders_now(), ORDERS_LIMIT_S);
}

static bool orders_must_stay(void) {
    return orders.is_off || orders.is_quiet || orders_is_late();
}

static void orders_look(void) {
    const uint32_t calls = approval_kit_calls();
    if (calls == orders.calls) return;
    if (orders_must_stay()) orders.wrong += 1u;
    if (orders.online != 0 || orders.is_out || calls != orders.calls + 1u) orders.twice += 1u;
    orders.is_out = true;
    orders.calls = calls;
}

static void orders_tick(uint16_t kind, uint32_t seconds) {
    (void)e2e_tick_kind(approval_kit_bench(), kind, seconds);
    orders_look();
}

static void orders_answer(ctest_t *test) {
    if (!orders.is_out) return;
    orders.is_out = false;
    orders.online += 1u;
    orders.sent += 1u;
    approval_kit_answer(test, ORDERS_SENT);
}

static void orders_resolve(ctest_t *test, const char *outcome) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char hex[33];
    char args[96];
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, ORDERS_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", hex, outcome);
    (void)approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
    orders.is_quiet = false;
}

static void orders_press(ctest_t *test) {
    if (orders.is_out) return;
    if (orders.online != 0) orders_resolve(test, "online");
    else orders_resolve(test, orders_below(4u) == 0 ? "not_online" : "send_again");
}

static bool orders_has_a_call(void) {
    return chan_sync_in_flight(posting_bench_sync(approval_kit_bench()), ORDERS_BOT) != NULL;
}

static void orders_restart(ctest_t *test) {
    const bool is_window = !orders.is_out && orders_has_a_call();
    if (is_window) orders.windows += 1u;
    approval_kit_restart(test);
    if (orders.is_out && orders_below(2u) == 0) orders.online += 1u;
    orders.is_out = false;
    if (is_window || orders_below(2u) == 0) orders_press(test);
}

static bool orders_is_live(void) {
    const publications_record *record = orders_record();
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE;
}

static void orders_schedule(ctest_t *test) {
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
}

static void orders_switch(bool is_on) {
    (void)e2e_set_switch(approval_kit_bench(), ORDERS_BOT, is_on ? 1u : 0u);
    orders.is_off = !is_on;
}

static void orders_mode(ctest_t *test, uint8_t mode) {
    approval_kit_mode(test, mode);
    if (mode == EDITORIAL_MODE_API) orders.is_off = false;
}

static void orders_person_posts(ctest_t *test) {
    if (orders_record() == NULL || orders_is_live()) return;
    orders_mode(test, EDITORIAL_MODE_MANUAL);
    orders_resolve(test, "online");
    orders_mode(test, EDITORIAL_MODE_API);
    if (!orders_is_live()) return;
    if (orders.online == 0 && !orders.is_out) orders.by_hand += 1u;
    orders.is_out = false;
    orders.online += 1u;
    if (orders_below(2u) == 0) orders_schedule(test);
}

static void orders_service(ctest_t *test, uint8_t service) {
    static const char NAME[4] = "chan";
    editorial_channel_desc event = {.channel = ORDERS_BOT, .mode = EDITORIAL_MODE_API, .service = service, .enabled = 1u,
                                    .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .lang_count = 1u, .langs = {'e', 'n'},
                                    .name_bytes = sizeof NAME, .flags = ORDERS_CAN_BOTH};
    unsigned char payload[sizeof event + sizeof NAME];
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, NAME, sizeof NAME);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, payload, sizeof payload), EVSTEP_DONE);
}

static void orders_other_service(ctest_t *test) {
    const bool was_on = !orders.is_off;
    if (orders_has_a_call()) orders.moved += 1u;
    orders_service(test, 4u);
    orders.is_off = true;
    if (orders_below(2u) == 0) orders_restart(test);
    if (orders_below(2u) == 0) orders_tick(CHANNELS_CLOCK_TICK, 1u);
    if (orders_below(2u) == 0) orders_answer(test);
    orders_service(test, 1u);
    CHECK(test, !chan_sync_switch_is_on(posting_bench_sync(approval_kit_bench()), ORDERS_BOT));
    orders_tick(CHANNELS_CLOCK_TICK, 1u);
    if (was_on) orders_switch(true);
}

static void orders_held_is_told(ctest_t *test) {
    const publications_record *record = orders_record();
    if (!orders.is_off || !orders_is_late() || record->state != EDITORIAL_PUB_DUE_STATE || record->mode != EDITORIAL_MODE_API) return;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    if (approval_kit_says("alert kind=posts_held channel=1 ")) orders.told += 1u;
    else orders.untold += 1u;
}

static void orders_quiet(ctest_t *test, bool is_quiet) {
    const editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, orders_now())};
    const uint16_t kind = is_quiet ? EDITORIAL_RULE_QUIET_DATE_SET : EDITORIAL_RULE_QUIET_DATE_REMOVED;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_QUIET_DATE_REMOVED, &date, sizeof date), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, &date, sizeof date), EVSTEP_DONE);
    orders.is_quiet = is_quiet;
}

static void orders_change(ctest_t *test) {
    const uint32_t what = orders_below(4u);
    const bool is_window = !orders.is_out && orders_has_a_call();
    if (what == 0) orders_switch(orders_below(2u) == 0);
    else if (what == 1u) orders_quiet(test, orders_below(2u) == 0);
    else if (what == 2u) simclock_advance(&approval_kit_bench()->clock, ORDERS_JUMP_S * 1000u);
    else orders_mode(test, orders_below(2u) == 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API);
    if (is_window && orders_must_stay()) orders.held += 1u;
}

static void orders_act(ctest_t *test) {
    const uint32_t action = orders_below(ORDERS_ACTIONS);
    if (action <= 4u) orders_tick(CHANNELS_CLOCK_TICK, 1u);
    else if (action <= 6u) orders_tick(EDITORIAL_CLOCK_TICK, 1u + orders_below(20u));
    else if (action <= 8u) orders_answer(test);
    else if (action <= 11u) orders_restart(test);
    else if (action <= 13u) orders_press(test);
    else if (action == 14u) orders_schedule(test);
    else if (action == 15u) orders_person_posts(test);
    else if (action == 16u) orders_other_service(test);
    else orders_change(test);
    orders_look();
    orders_held_is_told(test);
}

static void orders_end(ctest_t *test) {
    orders_mode(test, EDITORIAL_MODE_API);
    orders_switch(true);
    orders_quiet(test, false);
    if (orders_is_live()) orders_schedule(test);
    for (uint32_t turn = 0; turn < ORDERS_ENDS; turn++) {
        orders_tick(EDITORIAL_CLOCK_TICK, 5u);
        orders_tick(CHANNELS_CLOCK_TICK, 1u);
        orders_tick(CHANNELS_CLOCK_TICK, 1u);
        orders_answer(test);
    }
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    if (orders.online == 0 && approval_kit_says("alerts: 0")) orders.silent += 1u;
}

static void orders_limit(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = ORDERS_LIMIT_S};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
}

static void orders_play(ctest_t *test, uint64_t seed) {
    orders.random = 0xD1B54A32D192ED03ULL * (seed + 1u);
    orders.calls = 0;
    orders.online = 0;
    orders.is_out = false;
    orders.is_off = false;
    orders.is_quiet = false;
    approval_kit_open(test, ORDERS_BOT, ORDERS_CAN_BOTH);
    orders_limit(test);
    approval_kit_schedule(test, ORDERS_BOT, POSTING_BENCH_START_UTC + 90);
    for (uint32_t step = 0; step < ORDERS_STEPS; step++) orders_act(test);
    orders_end(test);
}

static void orders_judge(ctest_t *test, uint64_t first) {
    memset(&orders, 0, sizeof orders);
    for (uint64_t seed = first; seed < first + ORDERS_SEEDS; seed++) orders_play(test, seed);
    CHECK_EQ_U64(test, orders.twice, 0);
    CHECK_EQ_U64(test, orders.silent, 0);
    CHECK_EQ_U64(test, orders.wrong, 0);
    CHECK_EQ_U64(test, orders.untold, 0);
    CHECK(test, orders.by_hand >= 1u && orders.moved >= 1u && orders.told >= 1u);
    CHECK(test, orders.windows >= 2u && orders.sent >= 2u && orders.held >= 1u);
}

static void t_restart_orders_first(ctest_t *test) { orders_judge(test, 1u); }
static void t_restart_orders_second(ctest_t *test) { orders_judge(test, 1101u); }
static void t_restart_orders_third(ctest_t *test) { orders_judge(test, 2001u); }
static void t_restart_orders_fourth(ctest_t *test) { orders_judge(test, 3001u); }
static void t_restart_orders_fifth(ctest_t *test) { orders_judge(test, 3021u); }
static void t_restart_orders_sixth(ctest_t *test) { orders_judge(test, 5001u); }
static void t_restart_orders_seventh(ctest_t *test) { orders_judge(test, 6041u); }
static void t_restart_orders_eighth(ctest_t *test) { orders_judge(test, 7001u); }

static void orders_second_try(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = ORDERS_BUSY};
    approval_kit_open(test, ORDERS_BOT, ORDERS_CAN_BOTH);
    approval_kit_schedule(test, ORDERS_BOT, POSTING_BENCH_START_UTC + 90);
    for (uint32_t turn = 0; turn < 2u; turn++) (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    for (uint32_t turn = 0; turn < 400u && !orders_has_a_call(); turn++) (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
    CHECK(test, orders_has_a_call() && approval_kit_calls() == 1u);
}

static void t_restart_orders_a_second_try_goes_once(ctest_t *test) {
    orders_second_try(test);
    approval_kit_restart(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    orders_resolve(test, "send_again");
    for (uint32_t turn = 0; turn < 10u; turn++) {
        const uint32_t calls = approval_kit_calls();
        (void)e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5u);
        (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
        if (approval_kit_calls() != calls) approval_kit_answer(test, ORDERS_SENT);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), 2u);
}

CTEST_SUITE("posting_restart_orders",
            {"a_second_try_goes_once", t_restart_orders_a_second_try_goes_once},
            {"never_send_twice_first", t_restart_orders_first},
            {"never_send_twice_second", t_restart_orders_second},
            {"never_send_twice_third", t_restart_orders_third},
            {"never_send_twice_fourth", t_restart_orders_fourth},
            {"never_send_twice_fifth", t_restart_orders_fifth},
            {"never_send_twice_sixth", t_restart_orders_sixth},
            {"never_send_twice_seventh", t_restart_orders_seventh},
            {"never_send_twice_eighth", t_restart_orders_eighth})
