#include <string.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/hwmeter/hwothers.h"
#include "tools/hwmeter/hwprint.h"
#include "tools/hwmeter/hwsend.h"
#include "tools/hwmeter/hwstore.h"
#include "tools/hwmeter/hwsys.h"

static posix_clock_t main_clock;
static posix_fs_t main_folder;
static hwloop main_loop = {.ops = &hwsys_running, .ctx = &main_clock, .reader = {.ops = &hwsys_reading}};
static hwstore main_store = {.open_folder = hwsys_open_folder, .ctx = &main_folder};
static hwsend main_send = {.loop = &main_loop, .sys = &qmp_sys_libc};
static hwothers main_others = {.loop = &main_loop, .list_dirs = hwsys_list_dirs};

int main(int count, char **arguments) {
    if (!posix_clock_init_real(&main_clock) || !hwsys_catch_stop()) {
        return HWPRINT_BROKEN;
    }
    if (count > 1 && strcmp(arguments[1], "keep") == 0) {
        return hwstore_main(count, arguments, &main_loop, &main_store);
    }
    if (count > 1 && strcmp(arguments[1], "send") == 0) {
        return hwsend_main(count, arguments, &main_send);
    }
    if (count > 1 && strcmp(arguments[1], "others") == 0) {
        return hwothers_main(count, arguments, &main_others);
    }
    return hwprint_main(count, arguments, &main_loop);
}
