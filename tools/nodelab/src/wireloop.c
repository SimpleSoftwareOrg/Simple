#include "tools/nodelab/wireloop.h"

#include <errno.h>

#include "lib/io/posix_unix/posix_unix.h"
#include "tools/nodelab/wiresock.h"

enum { WIRE_PEER_ENDED = 0x2000 };

static const char *const END_WORDS[] = {"head_ended", "node_ended"};

static void shut(int32_t descriptor) {
    (void)punix_sys_libc.close(NULL, descriptor);
}

static uint64_t now_of(const wireloop *loop) {
    return loop->clock.ops->now_ms(loop->clock.ctx);
}

static void leave(wireloop *loop, int32_t source) {
    wireleave *place = &loop->leaves[0];
    for (uint32_t index = 1; index < WIRE_JOINS; index++) {
        if (loop->leaves[index].until_ms < place->until_ms) place = &loop->leaves[index];
    }
    if (place->until_ms != 0) shut(place->source);
    wiresock_finish(source);
    *place = (wireleave){.source = source, .until_ms = now_of(loop) + WIRE_LEAVE_MS};
}

static void close_join(wireloop *loop, wirejoin *join, const char *reason) {
    uint32_t dropped = join->passes[WIRE_INTO].held + join->passes[WIRE_FROM].held;
    shut(join->sources[WIRE_INTO]);
    leave(loop, join->sources[WIRE_FROM]);
    (void)fprintf(loop->log, "closed %u %u %s dropped=%u\n", join->node, join->number, reason, dropped);
    join->number = 0;
}

static void take_over(wireloop *loop, uint32_t node, uint32_t way, wirerule rule) {
    loop->rules.table[node][way] = rule;
    for (uint32_t index = 0; index < WIRE_JOINS; index++) {
        wirejoin *join = &loop->joins[index];
        if (join->number != 0 && join->node == node) wirepass_rule(&join->passes[way], rule);
    }
    (void)fprintf(loop->log, "rule %u %s %s %u\n", node, wirerules_ways[way], wirerules_words[rule.mode], rule.amount);
}

void wireloop_rules(wireloop *loop, const wirerules *rules) {
    for (uint32_t node = 0; node < WIRE_NODES; node++) {
        for (uint32_t way = 0; way < WIRE_WAYS; way++) {
            wirerule old = loop->rules.table[node][way];
            wirerule rule = rules->table[node][way];
            if (old.mode != rule.mode || old.amount != rule.amount) take_over(loop, node, way, rule);
        }
    }
}

static struct pollfd wish(wirejoin *join, uint32_t way, uint64_t now_ms) {
    wirepass *pass = &join->passes[way];
    int32_t events = 0;
    if (join->number == 0) return (struct pollfd){.fd = -1};
    if (!join->ended[way] && wirepass_room(pass).len > 0) events |= POLLIN;
    if (!join->ended[way] && pass->rule.mode == WIRE_HOLD) events |= WIRE_PEER_ENDED;
    if (wirepass_due(&join->passes[1 - way], now_ms).len > 0) events |= POLLOUT;
    return (struct pollfd){.fd = events != 0 ? join->sources[way] : -1, .events = (int16_t)events};
}

static int64_t moved(int64_t count) {
    return count == -EAGAIN || count == -EINTR ? 0 : count;
}

static bool is_end(int64_t count) {
    return count == 0 || moved(count) < 0;
}

static void take(wirejoin *join, uint32_t way, int32_t seen, uint64_t now_ms) {
    wirepass *pass = &join->passes[way];
    wireroom room = wirepass_room(pass);
    int64_t count;
    if (join->ended[way]) return;
    if (pass->rule.mode == WIRE_HOLD && (seen & (WIRE_PEER_ENDED | POLLHUP | POLLERR)) != 0) {
        join->ended[way] = true;
        return;
    }
    if (seen == 0 || room.len == 0) return;
    count = punix_sys_libc.recv(NULL, join->sources[way], room.ptr, room.len);
    join->ended[way] = is_end(count);
    if (count > 0) wirepass_add(pass, (uint32_t)count, now_ms);
}

static bool give(wirejoin *join, uint32_t way, uint64_t now_ms) {
    wirepass *pass = &join->passes[way];
    core_str_t due = wirepass_due(pass, now_ms);
    int64_t count = due.len > 0 ? moved(punix_sys_libc.send(NULL, join->sources[1 - way], due.ptr, due.len)) : 0;
    if (count < 0) wirepass_deafen(pass);
    return count > 0 && wirepass_sent(pass, (uint32_t)count);
}

static bool is_over(const wirejoin *join, uint32_t way) {
    const wirepass *pass = &join->passes[way];
    return join->ended[way] && (pass->held == 0 || pass->rule.mode == WIRE_HOLD);
}

static void step(wireloop *loop, wirejoin *join, const struct pollfd *polls) {
    uint64_t now_ms = now_of(loop);
    for (uint32_t way = 0; way < WIRE_WAYS; way++) {
        take(join, way, polls[way].revents, now_ms);
        if (give(join, way, now_ms)) {
            close_join(loop, join, "break");
            return;
        }
    }
    for (uint32_t way = 0; way < WIRE_WAYS; way++) {
        if (is_over(join, way)) {
            close_join(loop, join, END_WORDS[way]);
            return;
        }
    }
}

static void see_off(wireloop *loop, wireleave *place) {
    int64_t count;
    if (place->until_ms == 0) return;
    count = punix_sys_libc.recv(NULL, place->source, loop->waste, sizeof loop->waste);
    if (!is_end(count) && now_of(loop) < place->until_ms) return;
    shut(place->source);
    place->until_ms = 0;
}

static int32_t dial(const char *path) {
    int64_t head = punix_sys_libc.socket(NULL);
    if (head < 0 || head > INT32_MAX) return -1;
    if (punix_sys_libc.connect(NULL, (int32_t)head, path) == 0) return (int32_t)head;
    shut((int32_t)head);
    return -1;
}

static void open_join(wireloop *loop, wirejoin *join) {
    for (uint32_t way = 0; way < WIRE_WAYS; way++) {
        join->ended[way] = false;
        wirepass_start(&join->passes[way], loop->rules.table[join->node][way]);
    }
    join->number = ++loop->opened;
    (void)fprintf(loop->log, "open %u %u\n", join->node, join->number);
}

static void welcome(wireloop *loop) {
    uint32_t node = 0;
    uint32_t place = 0;
    int32_t caller = wiresock_accept(loop->listener, &node);
    int32_t head;
    if (caller < 0) return;
    while (place < WIRE_JOINS && loop->joins[place].number != 0) place++;
    head = place < WIRE_JOINS ? dial(loop->path) : -1;
    if (head < 0) {
        shut(caller);
        (void)fprintf(loop->log, "refused %u %s\n", node, place < WIRE_JOINS ? "nobody" : "full");
        return;
    }
    loop->joins[place].node = node;
    loop->joins[place].sources[WIRE_INTO] = head;
    loop->joins[place].sources[WIRE_FROM] = caller;
    open_join(loop, &loop->joins[place]);
}

static uint32_t wish_all(wireloop *loop, uint32_t most_ms) {
    uint64_t now_ms = now_of(loop);
    loop->polls[0] = (struct pollfd){.fd = loop->listener, .events = POLLIN};
    for (uint32_t index = 0; index < WIRE_JOINS * WIRE_WAYS; index++) {
        wirejoin *join = &loop->joins[index / WIRE_WAYS];
        loop->polls[1 + index] = wish(join, index % WIRE_WAYS, now_ms);
        most_ms = join->number != 0 ? wirepass_wait(&join->passes[index % WIRE_WAYS], now_ms, most_ms) : most_ms;
    }
    for (uint32_t index = 0; index < WIRE_JOINS; index++) {
        const wireleave *place = &loop->leaves[index];
        loop->polls[WIRE_LEAVES + index] = (struct pollfd){.fd = place->until_ms != 0 ? place->source : -1, .events = POLLIN};
    }
    return most_ms;
}

bool wireloop_turn(wireloop *loop, uint32_t most_ms) {
    most_ms = wish_all(loop, most_ms);
    if (poll(loop->polls, WIRE_POLLS, (int32_t)most_ms) < 0) return errno == EINTR;
    for (uint32_t index = 0; index < WIRE_JOINS; index++) {
        if (loop->joins[index].number != 0) step(loop, &loop->joins[index], &loop->polls[1 + index * WIRE_WAYS]);
        see_off(loop, &loop->leaves[index]);
    }
    if (loop->polls[0].revents != 0) welcome(loop);
    return true;
}
