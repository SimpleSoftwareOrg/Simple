#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

#include <stdio.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/system/tests/posting_kit_checks.h"

enum { WORLD_DAY_S = 86400, WORLD_ROUTE = 7, WORLD_ROUNDS = 400, WORLD_NEVER = INT32_MAX };

static const uint16_t world_ticks[FOLLOW_CLOCKS] = {EDITORIAL_CLOCK_TICK, CHANNELS_CLOCK_TICK, ASSIST_CLOCK_TICK};
static const char *const world_rules[FOLLOW_RULES] = {
    "none", "online_twice", "untold_after_withdrawal", "untold_after_hiding", "untold_after_change", "sent_unapproved", "approved_but_old",
    "touched_foreign", "asked_twice", "untrue_word", "person_overwritten", "never_quiet", "book_differs", "asked_for_nothing", "not_taken_down"};

static follow_world world;

follow_world *follow_now(void) {
    return &world;
}

const char *follow_rule_name(follow_rule rule) {
    return world_rules[rule];
}

void follow_tell(const char *what, uint32_t first, uint32_t second) {
    if (world.is_told_aloud != 0) (void)fprintf(stderr, "%8us  %s  %u %u\n", approval_kit_bench()->tick_at_s, what, first, second);
}

void follow_break(follow_rule rule, const char *how) {
    if (world.broken != FOLLOW_RULE_NONE) return;
    world.broken = rule;
    world.how = how;
    follow_tell(how, rule, 0);
}

bool follow_same_text(const follow_text *left, const follow_text *right) {
    return left->own == right->own && (left->own != 0 || left->night == right->night);
}

follow_message *follow_message_of(uint32_t number) {
    for (uint32_t index = 0; index < world.message_count; index++) {
        if (world.messages[index].number == number) return &world.messages[index];
    }
    return NULL;
}

follow_call *follow_call_out(void) {
    for (uint32_t index = world.call_count; index > 0; index--) {
        if (world.calls[index - 1u].is_out != 0) return &world.calls[index - 1u];
    }
    return NULL;
}

follow_call *follow_call_of(const char *pub) {
    for (uint32_t index = world.call_count; index > 0; index--) {
        if (memcmp(world.calls[index - 1u].pub, pub, FOLLOW_HEX - 1u) == 0) return &world.calls[index - 1u];
    }
    return NULL;
}

static void tick(uint32_t clock) {
    const uint32_t now_s = approval_kit_bench()->tick_at_s;
    const uint32_t passed = now_s - world.last_tick_s[clock];
    const clock_tick event = {.at_s = now_s, .missed = passed > 0 ? passed - 1u : 0u};
    world.last_tick_s[clock] = now_s;
    world.wake_at_s[clock] = WORLD_NEVER;
    posting_kit_i64(world.test, posting_bench_step(approval_kit_bench(), world_ticks[clock], &event, sizeof event), EVSTEP_DONE, __LINE__);
    follow_hear();
}

static uint32_t next_clock(void) {
    uint32_t next = world.first_clock;
    for (uint32_t clock = 0; clock < FOLLOW_CLOCKS; clock++) {
        if (world.wake_at_s[clock] < world.wake_at_s[next]) next = clock;
    }
    return next;
}

static uint32_t answer_due_at(void) {
    const follow_call *call = follow_call_out();
    const int64_t due_s = call == NULL ? WORLD_NEVER : call->until_us / 1000000 - POSTING_BENCH_START_UTC - 1;
    const uint32_t now_s = approval_kit_bench()->tick_at_s;
    return due_s > now_s ? posting_kit_u32((uint64_t)due_s) : now_s;
}

static void pass_to(uint32_t at_s) {
    posting_bench *bench = approval_kit_bench();
    if (at_s <= bench->tick_at_s) return;
    simclock_advance(&bench->clock, (uint64_t)(at_s - bench->tick_at_s) * 1000u);
    bench->tick_at_s = at_s;
}

static bool step_until(uint32_t until_s) {
    const uint32_t clock = next_clock();
    const uint32_t answer_s = answer_due_at();
    if (answer_s <= until_s && answer_s <= world.wake_at_s[clock]) {
        pass_to(answer_s);
        follow_answer(follow_call_out(), FOLLOW_END_DONE, true);
        return true;
    }
    if (world.wake_at_s[clock] > until_s) return false;
    pass_to(world.wake_at_s[clock]);
    tick(clock);
    return true;
}

void follow_wait(uint32_t seconds) {
    const uint32_t until_s = approval_kit_bench()->tick_at_s + seconds;
    for (uint32_t round = 0; round < WORLD_ROUNDS && world.broken == FOLLOW_RULE_NONE; round++) {
        if (!step_until(until_s)) break;
    }
    pass_to(until_s);
}

static uint32_t next_wake_in(void) {
    const uint32_t at_s = world.wake_at_s[next_clock()];
    const uint32_t now_s = approval_kit_bench()->tick_at_s;
    return at_s > now_s ? at_s - now_s : 0;
}

bool follow_is_quiet(void) {
    return next_wake_in() >= FOLLOW_QUIET_S;
}

void follow_settle(void) {
    for (uint32_t round = 0; round < WORLD_ROUNDS && world.broken == FOLLOW_RULE_NONE; round++) {
        follow_call *call = follow_call_out();
        if (call != NULL) {
            follow_answer(call, FOLLOW_END_DONE, true);
            continue;
        }
        if (follow_is_quiet()) return;
        follow_wait(next_wake_in());
    }
    if (world.broken == FOLLOW_RULE_NONE) follow_break(FOLLOW_RULE_NEVER_QUIET, "every call is answered and the modules still ask for ticks");
}

void follow_set_channel(uint8_t mode, uint16_t flags) {
    const e2e_chan_spec chan = {.channel = FOLLOW_CHANNEL, .mode = mode, .service = CHANNELS_SERVICE_BOT, .flags = flags, .image_max = 4, .outcome_class = 2};
    posting_kit_i64(world.test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE, __LINE__);
    world.flags = flags;
}

void follow_start_clocks(void) {
    for (uint32_t clock = 0; clock < FOLLOW_CLOCKS; clock++) world.wake_at_s[clock] = approval_kit_bench()->tick_at_s;
}

static bool can_be_deleted(const follow_message *message) {
    if (message->is_online == 0 || message->is_number_known == 0 || message->is_number_typed != 0 || message->last_delete != 0) return false;
    return (world.flags & EDITORIAL_CHAN_CAN_DELETE) != 0 && message->shows.place == world.place && world.is_by_hand == 0;
}

void follow_let_messages_be(void) {
    for (uint32_t index = 0; index < world.message_count; index++) world.messages[index].due_down_since = 0;
}

void follow_wish_down(bool is_by_person) {
    for (uint32_t index = 0; index < world.message_count && world.is_withdrawn == 0; index++) {
        follow_message *message = &world.messages[index];
        const bool is_first_wish = is_by_person || message->is_wished_gone == 0;
        message->due_down_since = is_first_wish && can_be_deleted(message) ? world.turn + 1u : 0;
    }
}

void follow_take_back(void) {
    world.turn++;
    world.withdrawn_at = world.turn;
    world.is_withdrawn = 1;
    world.has_approval = FOLLOW_NOT_APPROVED;
    for (uint32_t index = 0; index < world.message_count; index++) world.messages[index].is_wished_gone = 1;
    for (uint32_t index = 0; index < world.call_count; index++) world.calls[index].is_wished_gone = 1;
}

void follow_open(ctest_t *test, uint16_t flags) {
    const uint8_t is_told_aloud = world.is_told_aloud;
    memset(&world, 0, sizeof world);
    world.is_told_aloud = is_told_aloud;
    world.test = test;
    world.flags = flags;
    world.status = FOLLOW_EVENT_PUBLISHED;
    world.nights = 1;
    approval_kit_open(test, FOLLOW_CHANNEL, flags);
    follow_start_clocks();
    approval_kit_name(test, "Night 1");
    approval_kit_event(test, POSTING_BENCH_START_UTC + 20 * WORLD_DAY_S, FOLLOW_EVENT_PUBLISHED);
    follow_set_channel(EDITORIAL_MODE_API, flags);
    approval_kit_mode(test, EDITORIAL_MODE_API);
    posting_kit_i64(test, e2e_set_route(approval_kit_bench(), WORLD_ROUTE, FOLLOW_CHANNEL, "en"), EVSTEP_DONE, __LINE__);
    follow_hear();
    follow_wait(5);
}
