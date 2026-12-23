#include <string.h>

#include "apps/factory/out/src/out_internal.h"

static const char fout_usage[] =
    "usage: factory-out --socket S --log L --most N -- COMMAND WORD... -- PROGRAM ARGUMENT...\n";
static fout_state_t fout_main_state;

int32_t fout_main(int32_t argc, char *const *argv, char *const *envp) {
    fout_world_t world = {&pproc_sys_libc, NULL, &punix_sys_libc, NULL, &pproc_signals_libc, NULL, envp};
    fout_options_t options;
    if (!fout_options_read(argc, argv, &options)) {
        (void)fout_write_all(&world, 2, fout_usage, strlen(fout_usage));
        return FOUT_EXIT_USAGE;
    }
    int64_t code = fout_run(&fout_main_state, &world, &options);
    int32_t exit_code = 0;
    return pproc_int32_of(code, &exit_code) ? exit_code : FOUT_EXIT_FAIL;
}
