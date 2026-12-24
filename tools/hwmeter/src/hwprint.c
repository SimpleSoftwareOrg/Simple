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

static int hwprint_end(const hwloop *loop, int code, const char *reason) {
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

int hwprint_main(int count, char **arguments, hwloop *loop) {
    uint64_t seconds = 0;
    hwlevel_rc found;
    if (count != HWPRINT_ARGUMENTS || strcmp(arguments[1], "print") != 0) {
        return hwprint_end(loop, HWPRINT_REFUSED, "usage: hwmeter print MACHINE SECONDS GROUPS\n");
    }
    if (!hwprint_machine(loop, core_str_from_cstr(arguments[2]))) {
        return hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: MACHINE is a label of 1 to 32 bytes from a-z 0-9 -\n");
    }
    if (!core_parse_u64(core_str_from_cstr(arguments[3]), &seconds)) {
        return hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: SECONDS is a number, 0 for no end\n");
    }
    found = hwread_levels(&loop->reader, core_str_from_cstr(arguments[4]), &loop->set);
    if (found != HWLEVEL_OK) {
        return hwprint_end(loop, HWPRINT_REFUSED, hwprint_reasons[found]);
    }
    return hwloop_run(loop, seconds) ? HWPRINT_DONE : hwprint_end(loop, HWPRINT_BROKEN, "hwmeter: a clock or the output failed\n");
}
