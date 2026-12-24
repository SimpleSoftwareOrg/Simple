#include "tools/hwmeter/hwstore.h"

enum { HWSTORE_ARGUMENTS = 5 };

static bool hwstore_line(void *ctx, hwline *line) {
    hwkeep_add(ctx, line);
    return true;
}

int hwstore_main(int count, char **arguments, hwloop *loop, hwstore *store) {
    const hwloop_sink sink = {hwstore_line, &store->keep};
    ports_kfs_t folder;
    int code;
    if (count != HWSTORE_ARGUMENTS) {
        return hwprint_end(loop, HWPRINT_REFUSED, "usage: hwmeter keep MACHINE OUT GROUPS\n");
    }
    code = hwprint_start(loop, arguments[2], arguments[4]);
    if (code != HWPRINT_DONE) {
        return code;
    }
    if (!store->open_folder(store->ctx, arguments[3], &folder)) {
        return hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: OUT is a folder that exists\n");
    }
    hwkeep_open(&store->keep, folder);
    code = hwloop_run(loop, 0, &sink) ? HWPRINT_DONE : hwprint_end(loop, HWPRINT_BROKEN, "hwmeter: a clock failed\n");
    return hwkeep_flush(&store->keep) ? code : hwprint_end(loop, HWPRINT_BROKEN, "hwmeter: the last lines could not be written\n");
}
