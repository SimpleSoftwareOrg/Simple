#include "tools/hwmeter/hwloop.h"

#include "tools/hwmeter/hwturn.h"

enum { HWLOOP_SECOND_MS = 1000 };

static bool hwloop_take(hwloop *loop, hwloop_look *look) {
    hwloop_now now;
    if (!loop->ops->now(loop->ctx, &now)
        || !loop->ops->wait_until(loop->ctx, (now.steady_ms / HWLOOP_SECOND_MS + 1) * HWLOOP_SECOND_MS)
        || !loop->ops->now(loop->ctx, &look->now)) {
        return false;
    }
    hwread_shot(&loop->reader, &loop->set, &look->shot);
    return true;
}

static bool hwloop_print(hwloop *loop, const hwloop_look *before, const hwloop_look *after) {
    int64_t span_ms = after->now.steady_ms - before->now.steady_ms;
    core_buf_t into;
    if (span_ms <= 0 || span_ms > UINT32_MAX) {
        return false;
    }
    loop->line.at_ms = after->now.utc_ms;
    loop->line.span_ms = (uint32_t)span_ms;
    (void)hwturn_fill(&before->shot, &after->shot, &loop->line);
    loop->line.value[HWLINE_SELF_CPU_US] = (after->now.self_us - before->now.self_us) * HWLOOP_SECOND_MS / span_ms;
    loop->line.value[HWLINE_LOST] = 0;
    (void)core_buf_init(&into, loop->text, sizeof loop->text);
    return hwline_write(&into, &loop->line) && loop->ops->write(loop->ctx, core_buf_str(&into));
}

static bool hwloop_header(hwloop *loop) {
    core_buf_t into;
    (void)core_buf_init(&into, loop->text, sizeof loop->text);
    return hwline_write_header(&into) && loop->ops->write(loop->ctx, core_buf_str(&into));
}

bool hwloop_run(hwloop *loop, uint64_t seconds) {
    uint32_t last = 0;
    uint64_t passed = 0;
    int64_t start;
    if (!hwloop_header(loop) || !hwloop_take(loop, &loop->looks[0])) {
        return false;
    }
    start = loop->looks[0].now.steady_ms / HWLOOP_SECOND_MS;
    while (seconds == 0u || passed < seconds) {
        hwloop_look *before = &loop->looks[last];
        hwloop_look *after = &loop->looks[1u - last];
        if (!hwloop_take(loop, after) || !hwloop_print(loop, before, after)) {
            return false;
        }
        passed = (uint64_t)(after->now.steady_ms / HWLOOP_SECOND_MS - start);
        last = 1u - last;
    }
    return true;
}
