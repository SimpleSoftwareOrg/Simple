#include "lib/base/core/bytes.h"
#include "lib/sim/simrng/simrng.h"

enum { MIX_SHIFT_FIRST = 30, MIX_SHIFT_SECOND = 27, MIX_SHIFT_LAST = 31 };
enum { XOSHIRO_FACTOR_FIRST = 5, XOSHIRO_TURN = 7, XOSHIRO_FACTOR_LAST = 9, XOSHIRO_STATE_SHIFT = 17, XOSHIRO_STATE_TURN = 45 };
enum { STATE_WORD_BITS = sizeof(uint64_t) * CORE_BITS_OF_BYTE };
enum { STATE_LANE_A = 0, STATE_LANE_B, STATE_LANE_C, STATE_LANE_D };

static const uint64_t MIX_FACTOR_FIRST = 0xBF58476D1CE4E5B9u;
static const uint64_t MIX_FACTOR_SECOND = 0x94D049BB133111EBu;
static const uint64_t SPLITMIX_STEP = 0x9E3779B97F4A7C15u;

static uint64_t mix(uint64_t z) {
    z = (z ^ (z >> MIX_SHIFT_FIRST)) * MIX_FACTOR_FIRST;
    z = (z ^ (z >> MIX_SHIFT_SECOND)) * MIX_FACTOR_SECOND;
    return z ^ (z >> MIX_SHIFT_LAST);
}

static uint64_t splitmix_next(uint64_t *x) {
    *x += SPLITMIX_STEP;
    return mix(*x);
}

static uint64_t rotl(uint64_t v, unsigned k) {
    return (v << k) | (v >> (STATE_WORD_BITS - k));
}

void simrng_seed(simrng_t *r, uint64_t seed) {
    if (r == NULL) {
        return;
    }
    uint64_t x = seed;
    for (unsigned i = 0; i < sizeof r->s / sizeof r->s[0]; i++) {
        r->s[i] = splitmix_next(&x);
    }
}

uint64_t simrng_u64(simrng_t *r) {
    if (r == NULL) {
        return 0;
    }
    uint64_t *s = r->s;
    uint64_t result = rotl(s[STATE_LANE_B] * XOSHIRO_FACTOR_FIRST, XOSHIRO_TURN) * XOSHIRO_FACTOR_LAST;
    uint64_t t = s[STATE_LANE_B] << XOSHIRO_STATE_SHIFT;
    s[STATE_LANE_C] ^= s[STATE_LANE_A];
    s[STATE_LANE_D] ^= s[STATE_LANE_B];
    s[STATE_LANE_B] ^= s[STATE_LANE_C];
    s[STATE_LANE_A] ^= s[STATE_LANE_D];
    s[STATE_LANE_C] ^= t;
    s[STATE_LANE_D] = rotl(s[STATE_LANE_D], XOSHIRO_STATE_TURN);
    return result;
}

void simrng_split(const simrng_t *parent, uint64_t label, simrng_t *child) {
    if (parent == NULL || child == NULL) {
        return;
    }
    uint64_t h = label;
    for (unsigned i = 0; i < sizeof parent->s / sizeof parent->s[0]; i++) {
        h = mix(h ^ parent->s[i]);
    }
    simrng_seed(child, h);
}

uint64_t simrng_below(simrng_t *r, uint64_t n) {
    if (r == NULL || n <= 1) {
        return 0;
    }
    uint64_t lim = (UINT64_MAX - n + 1u) % n;
    uint64_t x = simrng_u64(r);
    while (x < lim) {
        x = simrng_u64(r);
    }
    return x % n;
}

static ports_random_err_t port_fill(void *ctx, void *buf, size_t len) {
    simrng_t *r = ctx;
    if (r == NULL) {
        return PORTS_RANDOM_E_FAIL;
    }
    if (len == 0) {
        return PORTS_RANDOM_OK;
    }
    if (buf == NULL) {
        return PORTS_RANDOM_E_ARG;
    }
    uint8_t *out = buf;
    uint64_t v = 0;
    for (size_t i = 0; i < len; i++) {
        if (i % sizeof v == 0) v = simrng_u64(r);
        out[i] = (v >> (CORE_BITS_OF_BYTE * (i % sizeof v))) & UINT8_MAX;
    }
    return PORTS_RANDOM_OK;
}

static const ports_random_ops_t k_ops = {port_fill};

ports_random_t simrng_port(simrng_t *r) {
    ports_random_t p = {&k_ops, r};
    return p;
}
