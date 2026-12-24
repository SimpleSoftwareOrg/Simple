#include "tools/nodelab/wirepass.h"

static uint32_t least(uint32_t one, uint32_t two) {
    return one < two ? one : two;
}

static uint32_t age(const wirepass *pass, uint32_t place, uint64_t now_ms) {
    return (uint32_t)now_ms - pass->came[place];
}

void wirepass_rule(wirepass *pass, wirerule rule) {
    pass->rule = rule;
    pass->left = rule.amount;
}

void wirepass_start(wirepass *pass, wirerule rule) {
    pass->start = 0;
    pass->held = 0;
    pass->deaf = false;
    wirepass_rule(pass, rule);
}

void wirepass_deafen(wirepass *pass) {
    pass->held = 0;
    pass->deaf = true;
}

wireroom wirepass_room(wirepass *pass) {
    uint32_t end = (pass->start + pass->held) % WIREPASS_BYTES;
    return (wireroom){pass->bytes + end, least(WIREPASS_BYTES - pass->held, WIREPASS_BYTES - end)};
}

void wirepass_add(wirepass *pass, uint32_t len, uint64_t now_ms) {
    if (pass->deaf) return;
    for (uint32_t index = 0; index < len; index++) {
        pass->came[(pass->start + pass->held + index) % WIREPASS_BYTES] = (uint32_t)now_ms;
    }
    pass->held += len;
}

core_str_t wirepass_due(const wirepass *pass, uint64_t now_ms) {
    uint32_t len = least(pass->held, WIREPASS_BYTES - pass->start);
    uint32_t ripe = 0;
    if (pass->rule.mode == WIRE_HOLD) len = 0;
    if (pass->rule.mode == WIRE_BREAK) len = least(len, pass->left);
    if (pass->rule.mode == WIRE_LATE) {
        while (ripe < len && age(pass, pass->start + ripe, now_ms) >= pass->rule.amount) ripe++;
        len = ripe;
    }
    return (core_str_t){pass->bytes + pass->start, len};
}

bool wirepass_sent(wirepass *pass, uint32_t len) {
    pass->start = (pass->start + len) % WIREPASS_BYTES;
    pass->held -= len;
    if (pass->rule.mode != WIRE_BREAK) return false;
    pass->left -= len;
    return pass->left == 0;
}

uint32_t wirepass_wait(const wirepass *pass, uint64_t now_ms, uint32_t most_ms) {
    uint32_t old = age(pass, pass->start, now_ms);
    if (pass->rule.mode != WIRE_LATE || pass->held == 0 || old >= pass->rule.amount) return most_ms;
    return least(most_ms, pass->rule.amount - old);
}
