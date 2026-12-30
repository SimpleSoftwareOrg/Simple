#include "tools/hwmeter/hwloop.h"

#include "tools/hwmeter/hwturn.h"

enum { HWLOOP_SECOND_MS = 1000 };

static void hwloop_disks(hwloop *loop, hwloop_look *look) {
    const hwloop_look *before = look == &loop->looks[0] ? &loop->looks[1] : &loop->looks[0];
    int64_t second = look->now.steady_ms / HWLOOP_SECOND_MS;
    if (second == loop->folders_second) {
        hwdisk_read_counters(&loop->reader, &loop->set, &before->disks, &look->disks);
        return;
    }
    hwdisk_read(&loop->reader, &loop->set, &loop->folders, &look->disks);
    loop->folders_second = second;
}

static bool hwloop_take(hwloop *loop, hwloop_look *look) {
    hwloop_now now;
    if (!loop->ops->now(loop->ctx, &now)
        || !loop->ops->wait_until(loop->ctx, (now.steady_ms / loop->pace_ms + 1) * loop->pace_ms)
        || !loop->ops->now(loop->ctx, &look->now)) {
        return false;
    }
    loop->looked_ms = look->now.steady_ms;
    hwread_shot(&loop->reader, &loop->set, &look->shot);
    hwloop_disks(loop, look);
    hwnet_read(&loop->reader, &look->cards);
    hwheat_read(&loop->reader, &look->disks, look->now.steady_ms, &loop->heat);
    return true;
}

static bool hwloop_give(hwloop *loop, const hwloop_look *before, const hwloop_look *after, const hwloop_sink *sink) {
    int64_t span_ms = after->now.steady_ms - before->now.steady_ms;
    if (span_ms <= 0 || span_ms > UINT32_MAX) {
        return false;
    }
    loop->line.at_ms = after->now.utc_ms;
    loop->line.span_ms = (uint32_t)span_ms;
    (void)hwturn_fill(&before->shot, &after->shot, &loop->line);
    hwdisk_fill(&before->disks, &after->disks, &loop->line);
    hwnet_fill(&before->cards, &after->cards, &loop->line);
    hwheat_fill(&loop->heat, &loop->line);
    loop->line.value[HWLINE_SELF_CPU_US] = (after->now.self_us - before->now.self_us) * HWLOOP_SECOND_MS / span_ms;
    loop->line.value[HWLINE_LOST] = 0;
    return sink->take(sink->ctx, &loop->line);
}

static bool hwloop_begin(hwloop *loop) {
    loop->pace_ms = HWLOOP_PACE_MS;
    loop->folders_second = INT64_MIN;
    return hwloop_take(loop, &loop->looks[0]);
}

bool hwloop_run(hwloop *loop, uint64_t seconds, const hwloop_sink *sink) {
    uint32_t last = 0;
    int64_t start;
    if (!hwloop_begin(loop)) {
        return false;
    }
    start = loop->looks[0].now.steady_ms / HWLOOP_SECOND_MS;
    for (uint64_t passed = 0; seconds == 0u || passed < seconds; last = 1u - last) {
        hwloop_look *after = &loop->looks[1u - last];
        bool taken = hwloop_take(loop, after);
        if (!taken || loop->ops->stopping(loop->ctx)) {
            return taken;
        }
        if (!hwloop_give(loop, &loop->looks[last], after, sink)) {
            return false;
        }
        passed = (uint64_t)(after->now.steady_ms / HWLOOP_SECOND_MS - start);
    }
    return true;
}
