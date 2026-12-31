#include "apps/factory/launch/tests/launchpart.h"

#include "apps/factory/launch/factory_call.h"
#include "apps/factory/launch/launch.h"
#include "apps/factory/launch/launch_stand_in.h"
#include "apps/factory/launch/launch_test.h"
#include "apps/factory/launch/tests/scriptbox.h"
#include "apps/factory/leaks/leaks_scan.h"

bool launchpart_passes(const char *part) {
    static const char *const folders[] = {"leaks", "launch", "launch/tests"};
    const scriptbox_file files[] = {
        {"leaks/factory-scan", factory_leaks_scan, factory_leaks_scan_len},
        {"launch/launch", factory_launch_script, factory_launch_script_len},
        {"launch/factory-call", factory_call_script, factory_call_script_len},
        {"launch/tests/stand_in", factory_launch_stand_in, factory_launch_stand_in_len},
        {"launch/tests/launch_test.sh", factory_launch_test_script, factory_launch_test_script_len},
    };
    const scriptbox box = {.folders = folders, .folder_count = sizeof folders / sizeof folders[0], .files = files,
                           .file_count = sizeof files / sizeof files[0], .script = "launch/tests/launch_test.sh", .socket_folder = "launch/tests"};
    return scriptbox_run(&box, part) == SCRIPTBOX_PASSED;
}
