/* posix_clock: monotonic and wall ports over a clock_gettime seam. */
#include "lib/io/posix_clock/posix_clock.h"

#include "lib/base/core/units.h"

enum { LAST_NANO = CORE_NANOS_PER_SECOND - 1 };

enum { MICROS_PER_SECOND = 1000000, MICROS_PER_MILLI = 1000, NANOS_PER_MICRO = 1000 };

/* One seam call; true iff it returned a valid reading. Counts a fault otherwise. */
static bool read_clock(posix_clock_t *c, int clock_id, int64_t *sec, int64_t *nsec) {
    int64_t s;
    int64_t n;
    int64_t rc = c->sys->gettime(c->sys_ctx, clock_id, &s, &n);
    if (rc != 0 || s < 0 || n < 0 || n > LAST_NANO) {
        c->faults++;
        return false;
    }
    *sec = s;
    *nsec = n;
    return true;
}

/* sec * 1000 + nsec / 1000000, saturating at UINT64_MAX. Inputs are valid readings. */
static uint64_t to_ms(int64_t sec, int64_t nsec) {
    uint64_t frac = (uint64_t)(nsec / CORE_NANOS_PER_MILLI);
    uint64_t s = (uint64_t)sec;
    if (s > UINT64_MAX / CORE_MILLIS_PER_SECOND) {
        return UINT64_MAX;
    }
    s *= CORE_MILLIS_PER_SECOND;
    uint64_t total = s + frac;
    return total < s ? UINT64_MAX : total;
}

static uint64_t mono_now(void *ctx) {
    posix_clock_t *c = ctx;
    if (c == NULL) {
        return 1;
    }
    int64_t sec;
    int64_t nsec;
    if (read_clock(c, POSIX_CLOCK_MONOTONIC, &sec, &nsec)) {
        uint64_t ms = to_ms(sec, nsec);
        if (ms > c->last_ms) {
            c->last_ms = ms;
        }
    }
    return c->last_ms;
}

static ports_wall_err_t wall_now(void *ctx, ports_wall_time_t *out) {
    posix_clock_t *c = ctx;
    if (out == NULL) {
        return PORTS_WALL_E_ARG;
    }
    if (c == NULL) {
        return PORTS_WALL_E_UNSYNCED;
    }
    int64_t sec;
    int64_t nsec;
    if (!read_clock(c, POSIX_CLOCK_REALTIME, &sec, &nsec)) {
        return PORTS_WALL_E_UNSYNCED;
    }
    /* Whole seconds of the offset (truncated) and a ms part in -999..999, then one floor normalisation. */
    int64_t q = c->wall_offset_ms / CORE_MILLIS_PER_SECOND;
    int64_t t = nsec / CORE_NANOS_PER_MILLI + c->wall_offset_ms % CORE_MILLIS_PER_SECOND; /* -999..1998 */
    if (t < 0) {
        t += CORE_MILLIS_PER_SECOND;
        q -= 1;
    } else if (t >= CORE_MILLIS_PER_SECOND) {
        t -= CORE_MILLIS_PER_SECOND;
        q += 1;
    }
    if (q > INT64_MAX - sec) { /* sec >= 0, so the bound cannot overflow */
        c->faults++;
        return PORTS_WALL_E_UNSYNCED;
    }
    out->sec = sec + q;
    out->ms = t & UINT16_MAX;
    return PORTS_WALL_OK;
}

static const ports_clock_ops_t k_clock_ops = {mono_now};
static const ports_wall_ops_t k_wall_ops = {wall_now};

bool posix_clock_init(posix_clock_t *c, const posix_clock_sys_t *sys, void *sys_ctx) {
    if (c == NULL || sys == NULL || sys->gettime == NULL) {
        return false;
    }
    c->sys = sys;
    c->sys_ctx = sys_ctx;
    c->last_ms = 1;
    c->last_us = 1;
    c->faults = 0;
    c->wall_offset_ms = 0;
    return true;
}

bool posix_clock_init_real(posix_clock_t *c) {
    return posix_clock_init(c, &posix_clock_sys_libc, NULL);
}

void posix_clock_set_wall_offset(posix_clock_t *c, int64_t offset_ms) {
    if (c != NULL) {
        c->wall_offset_ms = offset_ms;
    }
}

ports_clock_t posix_clock_port(posix_clock_t *c) {
    ports_clock_t p = {&k_clock_ops, c};
    return p;
}

ports_wall_t posix_wall_port(posix_clock_t *c) {
    ports_wall_t p = {&k_wall_ops, c};
    return p;
}

uint64_t posix_clock_now_us(posix_clock_t *c) {
    int64_t sec = 0;
    int64_t nsec = 0;
    uint64_t now;
    if (c == NULL) return 1;
    if (!read_clock(c, POSIX_CLOCK_MONOTONIC, &sec, &nsec) || sec >= INT64_MAX / MICROS_PER_SECOND) return c->last_us;
    now = (uint64_t)(sec * MICROS_PER_SECOND + nsec / NANOS_PER_MICRO);
    if (now > c->last_us) c->last_us = now;
    return c->last_us;
}

int64_t posix_clock_utc_us(posix_clock_t *c) {
    ports_wall_time_t now;
    if (wall_now(c, &now) != PORTS_WALL_OK || now.sec <= 0 || now.sec >= INT64_MAX / MICROS_PER_SECOND) return 0;
    return now.sec * MICROS_PER_SECOND + (int64_t)now.ms * MICROS_PER_MILLI;
}

uint64_t posix_clock_faults(const posix_clock_t *c) {
    return c == NULL ? 0 : c->faults;
}
