#include "lib/io/posix_clock/posix_clock.h"
#include "tools/hwmeter/hwprint.h"
#include "tools/hwmeter/hwsys.h"

static posix_clock_t main_clock;
static hwloop main_loop = {.ops = &hwsys_running, .ctx = &main_clock, .reader = {.ops = &hwsys_reading}};

int main(int count, char **arguments) {
    if (!posix_clock_init_real(&main_clock)) {
        return HWPRINT_BROKEN;
    }
    return hwprint_main(count, arguments, &main_loop);
}
