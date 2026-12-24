#include "tools/hwmeter/hwprint.h"

#include <string.h>

#include "lib/base/core/parse.h"

enum { HWPRINT_ARGUMENTS = 5 };

static const char *const hwprint_reasons[] = {
    [HWLEVEL_BAD_PATH] = "hwmeter: a group is a path below /sys/fs/cgroup, such as / or /work/box\n",
    [HWLEVEL_TOO_MANY] = "hwmeter: at most four groups\n",
    [HWLEVEL_INSIDE] = "hwmeter: one group lies inside another\n",
    [HWLEVEL_TOO_DEEP] = "hwmeter: the common parent of the groups lies too deep\n",
    [HWLEVEL_NO_OWN] = "hwmeter: the own group of this program is not below /sys/fs/cgroup\n",
};

int hwprint_end(const hwloop *loop, int code, const char *reason) {
    (void)loop->ops->complain(loop->ctx, core_str_from_cstr(reason));
    return code;
}

static bool hwprint_machine(hwloop *loop, core_str_t label) {
    core_buf_t into;
    memset(&loop->line, 0, sizeof loop->line);
    if (label.len > HWLINE_MACHINE_MAX) {
        return false;
    }
    memcpy(loop->line.machine, label.ptr, label.len);
    loop->line.machine_len = (uint8_t)label.len;
    loop->line.fold = HWLINE_FOLD_ONE;
    loop->line.seen = 1;
    (void)core_buf_init(&into, loop->text, sizeof loop->text);
    return hwline_write(&into, &loop->line);
}

int hwprint_start(hwloop *loop, const char *machine, const char *groups) {
    hwlevel_rc found;
    if (!hwprint_machine(loop, core_str_from_cstr(machine))) {
        return hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: MACHINE is a label of 1 to 32 bytes from a-z 0-9 -\n");
    }
    found = hwread_levels(&loop->reader, core_str_from_cstr(groups), &loop->set);
    return found == HWLEVEL_OK ? HWPRINT_DONE : hwprint_end(loop, HWPRINT_REFUSED, hwprint_reasons[found]);
}

static bool hwprint_header(hwloop *loop) {
    core_buf_t into;
    (void)core_buf_init(&into, loop->text, sizeof loop->text);
    return hwline_write_header(&into) && loop->ops->write(loop->ctx, core_buf_str(&into));
}

static bool hwprint_line(void *ctx, hwline *line) {
    hwloop *loop = ctx;
    core_buf_t into;
    (void)core_buf_init(&into, loop->text, sizeof loop->text);
    return hwline_write(&into, line) && loop->ops->write(loop->ctx, core_buf_str(&into));
}

int hwprint_main(int count, char **arguments, hwloop *loop) {
    const hwloop_sink sink = {hwprint_line, loop};
    uint64_t seconds = 0;
    int code;
    if (count != HWPRINT_ARGUMENTS || strcmp(arguments[1], "print") != 0) {
        return hwprint_end(loop, HWPRINT_REFUSED, "usage: hwmeter print MACHINE SECONDS GROUPS, or hwmeter keep MACHINE OUT GROUPS\n");
    }
    if (!core_parse_u64(core_str_from_cstr(arguments[3]), &seconds)) {
        return hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: SECONDS is a number, 0 for no end\n");
    }
    code = hwprint_start(loop, arguments[2], arguments[4]);
    if (code != HWPRINT_DONE) {
        return code;
    }
    return hwprint_header(loop) && hwloop_run(loop, seconds, &sink) ? HWPRINT_DONE
                                                                    : hwprint_end(loop, HWPRINT_BROKEN, "hwmeter: a clock or the output failed\n");
}
