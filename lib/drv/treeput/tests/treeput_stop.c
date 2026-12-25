#include <errno.h>

#include "lib/drv/treeput/tests/treeput_real.h"

static uint32_t calls_left = TREEPUTREAL_NEVER;
static int stop_error = EIO;
static bool stopped;

void treeputstop_after(uint32_t calls) {
    calls_left = calls;
    stop_error = EIO;
    stopped = false;
}

void treeputstop_answer(int error) {
    stop_error = error;
}

bool treeputstop_stopped(void) {
    return stopped;
}

static bool lives(void) {
    stopped = stopped || calls_left == 0;
    if (!stopped) calls_left--;
    return !stopped;
}

static int stop_open(void *context, const treeput_place *folder) {
    return lives() ? treeput_sys_libc.open(context, folder) : -stop_error;
}

static void stop_close(void *context, int folder) {
    treeput_sys_libc.close(context, folder);
}

static int stop_make(void *context, const treeput_place *folder) {
    return lives() ? treeput_sys_libc.make(context, folder) : -stop_error;
}

static int stop_write(void *context, const treeput_place *file, core_str_t bytes, bool executable) {
    const bool was_stopped = stopped;
    if (lives()) return treeput_sys_libc.write(context, file, bytes, executable);
    if (!was_stopped) (void)treeput_sys_libc.write(context, file, (core_str_t){bytes.ptr, bytes.len / 2u}, executable);
    return -stop_error;
}

static int stop_link(void *context, const treeput_place *link, const char *target) {
    return lives() ? treeput_sys_libc.link(context, link, target) : -stop_error;
}

static int stop_move(void *context, const treeput_place *from, const treeput_place *target) {
    return lives() ? treeput_sys_libc.move(context, from, target) : -stop_error;
}

static int stop_remove(void *context, const treeput_place *place, bool folder) {
    return lives() ? treeput_sys_libc.remove(context, place, folder) : -stop_error;
}

static int stop_allow(void *context, const treeput_place *folder) {
    return lives() ? treeput_sys_libc.allow(context, folder) : -stop_error;
}

static int64_t stop_read(void *context, const treeput_place *file, char *bytes, size_t capacity) {
    return lives() ? treeput_sys_libc.read(context, file, bytes, capacity) : -stop_error;
}

static int64_t stop_list(void *context, int folder, char *names, size_t capacity) {
    return lives() ? treeput_sys_libc.list(context, folder, names, capacity) : -stop_error;
}

const treeput_sys treeputstop_sys = {
    .open = stop_open,
    .close = stop_close,
    .make = stop_make,
    .write = stop_write,
    .link = stop_link,
    .move = stop_move,
    .remove = stop_remove,
    .allow = stop_allow,
    .read = stop_read,
    .list = stop_list,
};
