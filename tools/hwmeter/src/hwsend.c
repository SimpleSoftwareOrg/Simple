#include "tools/hwmeter/hwsend.h"

#include "lib/base/core/parse.h"

enum { HWSEND_SECOND_MS = 1000, HWSEND_MS_US = 1000 };

static const char hwsend_word[] = "pace 100 ";

static bool hwsend_wish(core_str_t line, int64_t *lasts_ms) {
    size_t word = sizeof hwsend_word - 1u;
    uint64_t seconds = 0;
    if (!core_str_starts_with(line, core_str_from_cstr(hwsend_word)) || !core_parse_u64((core_str_t){line.ptr + word, line.len - word}, &seconds)) {
        return false;
    }
    *lasts_ms = seconds <= HWSEND_FAST_MOST_S ? (int64_t)seconds * HWSEND_SECOND_MS : 0;
    return *lasts_ms > 0;
}

static void hwsend_hear(hwsend *send) {
    for (uint32_t index = 0; index < HWSEND_WISHES; index++) {
        char line[HWSEND_HEARD_BYTES];
        size_t length = 0;
        int64_t lasts_ms = 0;
        qmp_io_rc heard = qmp_io_recv_line(&send->out.line, line, sizeof line, &length);
        if (heard != QMP_IO_OK && heard != QMP_IO_TOO_LONG) {
            return;
        }
        if (heard == QMP_IO_OK && hwsend_wish((core_str_t){line, length}, &lasts_ms)) {
            send->fast_until_ms = send->loop->looked_ms + lasts_ms;
        }
    }
}

static bool hwsend_line(void *ctx, hwline *line) {
    hwsend *send = ctx;
    measureframe_record record;
    if (hwevent_write(line, HWSEND_SOURCE, &send->event, &record)) {
        measureout_say(&send->out, &record);
    }
    measureout_turn(&send->out, (uint64_t)send->loop->looked_ms);
    hwsend_hear(send);
    send->loop->pace_ms = send->loop->looked_ms < send->fast_until_ms ? HWSEND_FAST_MS : HWLOOP_PACE_MS;
    return true;
}

static bool hwsend_open(hwsend *send, const char *place, uint32_t machine, const hwloop_now *now) {
    measureout_settings settings = {.program = core_str_from_cstr("hwmeter"), .place = core_str_from_cstr(place), .buffer = send->buffer};
    settings.source = (measure_source){.source = HWSEND_SOURCE, .machine = machine, .starts = (uint64_t)now->utc_ms};
    settings.source.clock_us = now->steady_ms * HWSEND_MS_US;
    settings.time_us = now->utc_ms * HWSEND_MS_US;
    settings.buffer_bytes = sizeof send->buffer;
    settings.sys = send->sys;
    settings.sys_context = send->sys_context;
    send->fast_until_ms = 0;
    if (settings.place.len == 0u || !measureout_init(&send->out, &settings)) {
        return false;
    }
    send->out.line.rx_buf = send->heard;
    send->out.line.rx_cap = sizeof send->heard;
    return true;
}

static const char *hwsend_ready(hwsend *send, char **arguments) {
    uint64_t machine = 0;
    hwloop_now now;
    if (!core_parse_u64(core_str_from_cstr(arguments[2]), &machine) || machine == 0u || machine > UINT32_MAX) {
        return "hwmeter: the machine is a number from 1 to 4294967295\n";
    }
    if (!send->loop->ops->now(send->loop->ctx, &now) || now.utc_ms <= 0) {
        return "hwmeter: the clock is not set\n";
    }
    return hwsend_open(send, arguments[3], (uint32_t)machine, &now) ? NULL : "hwmeter: SOCKET is a path of 1 to 107 bytes\n";
}

int hwsend_main(int count, char **arguments, hwsend *send) {
    const hwloop_sink sink = {hwsend_line, send};
    int code = hwprint_start(count, arguments, send->loop);
    const char *reason;
    if (code != HWPRINT_DONE) {
        return code;
    }
    reason = hwsend_ready(send, arguments);
    if (reason != NULL) {
        return hwprint_end(send->loop, HWPRINT_REFUSED, reason);
    }
    code = hwloop_run(send->loop, 0, &sink) ? HWPRINT_DONE : hwprint_end(send->loop, HWPRINT_BROKEN, "hwmeter: a clock failed\n");
    measureout_close(&send->out);
    return code;
}
