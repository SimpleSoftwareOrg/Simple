#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/hwmeter/hwsys.h"
#include "tools/lake/straywork/straysys.h"
#include "tools/lake/straywork/straywork.h"

static posix_clock_t main_clock;
static posix_fs_t main_folder;
static straywork main_work = {
    .ops = &hwsys_running,
    .ctx = &main_clock,
    .open_folder = hwsys_open_folder,
    .folder_ctx = &main_folder,
    .look = {.processes = straysys_processes, .reader = {.ops = &hwsys_reading}},
};

int main(int count, char **arguments) {
    if (!posix_clock_init_real(&main_clock) || !hwsys_catch_stop()) {
        return STRAYWORK_BROKEN;
    }
    return straywork_main(count, arguments, &main_work);
}
