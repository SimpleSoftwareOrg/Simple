#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum { DISK_SETTINGS_BYTES = 1024 };

static const char disk_marker[] = "zzqxmarker";
static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char settings[DISK_SETTINGS_BYTES];

static bool disk_roots_given(const char *roots) {
    core_buf_t text;
    if (!core_buf_init(&text, settings, sizeof settings)) {
        return false;
    }
    core_buf_put_str(&text, core_str_from_cstr(sim_host.credentials));
    core_buf_put_str(&text, core_str_from_cstr("FACTORY_DISK_ROOTS="));
    core_buf_put_str(&text, core_str_from_cstr(roots));
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    return core_buf_cstr(&text) != NULL && !core_buf_overflow(&text);
}

static bool disk_starts_with(const char *roots) {
    hostsim_config given = {.root = &factory_root_config};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) {
        return false;
    }
    if (roots != NULL) {
        given.credentials = settings;
        if (!disk_roots_given(roots) || !hostsim_init(&sim_host, &given)) {
            return false;
        }
    }
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock)) {
        return false;
    }
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool disk_refused_with(const char *roots) {
    return !disk_starts_with(roots) &&
           hostsim_said(&sim_host, "FACTORY_DISK_ROOTS") == 1u &&
           hostsim_said(&sim_host, disk_marker) == 0u;
}

static void t_the_factory_starts_with_the_setting(ctest_t *test) {
    CHECK(test, disk_starts_with(NULL));
    CHECK(test, disk_starts_with("/srv/disk:50:1:mount:-private,/srv/other:20:0:!hidden"));
}

static void t_a_bad_disk_setting_stops_the_start_by_name(ctest_t *test) {
    CHECK(test, disk_refused_with("/srv/zzqxmarker:9:9"));
    CHECK(test, disk_refused_with("/srv/zzqxmarker:1:0,"));
    CHECK(test, disk_refused_with("/srv/zzqxmarker:1:0,/srv/zzqxmarker:2:1"));
    CHECK(test, disk_refused_with("/srv/zzqxmarker:1:0,/srv/b:1:0,/srv/c:1:0,/srv/d:1:0,/srv/e:1:0,/srv/f:1:0"));
    CHECK(test, disk_refused_with("/srv/hostsim/work:0:1"));
}

CTEST_SUITE("factory_disk",
            {"the_factory_starts_with_the_setting", t_the_factory_starts_with_the_setting},
            {"a_bad_disk_setting_stops_the_start_by_name", t_a_bad_disk_setting_stops_the_start_by_name})
