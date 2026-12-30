#include <asm/fcntl.h>
#include <errno.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxrun/src/boxrun_parts.h"

enum {
    BOXRUN_FOLDER_MODE = 0700,
    BOXRUN_PATH_BYTES = 1024,
    BOXRUN_BOOT_TEXT = 36,
    BOXRUN_BOOT_DIGITS = 16,
    BOXRUN_OUTPUT_BYTES = 67108864,
    BOXRUN_ERROR_BYTES = 4194304,
    BOXRUN_OUTPUT_WAIT_MS = 2000,
    BOXRUN_START_WAIT_MS = 10,
    BOXRUN_TURN_WAIT_MS = 500,
    BOXRUN_DRAIN_MS = 1000,
    BOXRUN_RETRY_MS = 5000,
    BOXRUN_STOP_LOOK_MS = 500,
    BOXRUN_TERM_WAIT_MS = 5000,
    BOXRUN_CLEAR_LIMIT_MS = 60000,
    BOXRUN_CLEAR_AGAIN_MS = 1000,
    BOXRUN_CLEAR_RETRY_MS = 30000,
    BOXRUN_CLEAR_GAP_MS = 5000
};

static const char boxrun_boot_path[] = "/proc/sys/kernel/random/boot_id";
static const char boxrun_halt_name[] = "/HALT";

static bool boxrun_folder_there(const char *folder) {
    int64_t opened = pproc_sys_libc.open(NULL, folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    if (opened >= 0) {
        (void)pproc_sys_libc.close(NULL, opened);
    }
    return opened >= 0;
}

static bool boxrun_boot_digits(const char *text, uint64_t *boot) {
    static const char digits[] = "0123456789abcdef";
    uint32_t count = 0;
    *boot = 0;
    for (size_t place = 0; place < BOXRUN_BOOT_TEXT && count < BOXRUN_BOOT_DIGITS; place++) {
        const char *digit = memchr(digits, text[place], sizeof digits - 1u);
        if (digit != NULL) {
            *boot = *boot * (sizeof digits - 1u) + (uint64_t)(digit - digits);
            count++;
        } else if (text[place] != '-') {
            return false;
        }
    }
    return count == BOXRUN_BOOT_DIGITS;
}

static bool boxrun_read_boot(uint64_t *boot) {
    char text[BOXRUN_BOOT_TEXT] = {0};
    int32_t file = 0;
    int64_t opened = pproc_sys_libc.open(NULL, boxrun_boot_path, O_RDONLY | O_CLOEXEC, 0);
    int64_t bytes;
    if (opened < 0 || !pproc_int32_of(opened, &file)) {
        return false;
    }
    bytes = pproc_sys_libc.read(NULL, file, text, sizeof text);
    (void)pproc_sys_libc.close(NULL, opened);
    return bytes == BOXRUN_BOOT_TEXT && boxrun_boot_digits(text, boot);
}

bool boxrun_halted(const boxrun *run) {
    static char name[BOXRUN_PATH_BYTES];
    core_buf_t path;
    int64_t opened;
    if (run->word == BOXRUN_SETTLE) {
        return false;
    }
    core_buf_start(&path, name, sizeof name - 1u);
    core_buf_put_str(&path, core_str_from_cstr(run->folder));
    core_buf_put_str(&path, core_str_from_cstr(boxrun_halt_name));
    if (core_buf_overflow(&path)) {
        return true;
    }
    name[core_buf_str(&path).len] = '\0';
    opened = pproc_sys_libc.open(NULL, name, O_PATH | O_NOFOLLOW | O_CLOEXEC, 0);
    if (opened >= 0) {
        (void)pproc_sys_libc.close(NULL, opened);
    }
    return opened != -(int64_t)ENOENT;
}

static void boxrun_fill(boxrun *run, boxkeep_config *config) {
    *config = (boxkeep_config){.files = posix_fs_port(&run->files),
                               .lock = pflock_port(&run->lock),
                               .clock = posix_clock_port(&run->clock),
                               .sys = &pproc_sys_libc,
                               .lock_folder = core_str_from_cstr(run->folder),
                               .limits = {BOXRUN_OUTPUT_BYTES, BOXRUN_ERROR_BYTES},
                               .lock_wait_ms = 0,
                               .output_wait_ms = BOXRUN_OUTPUT_WAIT_MS,
                               .start_wait_ms = BOXRUN_START_WAIT_MS,
                               .turn_wait_ms = BOXRUN_TURN_WAIT_MS,
                               .drain_ms = BOXRUN_DRAIN_MS,
                               .retry_ms = BOXRUN_RETRY_MS,
                               .stop_look_ms = BOXRUN_STOP_LOOK_MS,
                               .term_wait_ms = BOXRUN_TERM_WAIT_MS,
                               .clear_limit_ms = BOXRUN_CLEAR_LIMIT_MS,
                               .clear_again_ms = BOXRUN_CLEAR_AGAIN_MS,
                               .clear_retry_ms = BOXRUN_CLEAR_RETRY_MS,
                               .clear_gap_ms = BOXRUN_CLEAR_GAP_MS};
}

int32_t boxrun_open(boxrun *run, boxkeep_config *config) {
    if (!boxrun_folder_there(run->folder)
        || posix_fs_open(&run->files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){run->folder, BOXRUN_FOLDER_MODE}) != PORTS_KFS_OK) {
        return BOXRUN_NO_FOLDER;
    }
    if (!posix_clock_init_real(&run->clock) || !pflock_init_real(&run->lock)) {
        return BOXRUN_NO_PORTS;
    }
    boxrun_fill(run, config);
    if (!boxrun_read_boot(&config->boot)) {
        return BOXRUN_NO_PORTS;
    }
    return boxrun_halted(run) ? BOXRUN_HALTED : BOXRUN_OK;
}
