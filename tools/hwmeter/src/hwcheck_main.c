#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "tools/hwmeter/hwburn.h"
#include "tools/hwmeter/hwsys.h"

enum { MAIN_GOOD = 0, MAIN_BAD = 1, MAIN_REFUSED = 2, MAIN_JUDGE_WORDS = 4, MAIN_BURN_WORDS = 6 };
enum { MAIN_LINES_MAX = 2097152, MAIN_ROWS_MAX = 8192, MAIN_SECONDS_MIN = 3, MAIN_SECONDS_MAX = 600, MAIN_SECOND_MS = 1000 };

static posix_clock_t main_clock;
static _Alignas(4096) uint8_t main_memory[(size_t)HWBURN_MIB_MAX * HWBURN_MIB];
static char main_path[HWREAD_PATH_MAX];
static char main_lines[MAIN_LINES_MAX];
static char main_truths[MAIN_ROWS_MAX];
static char main_rows[MAIN_ROWS_MAX];
static hwline main_line;
static int32_t main_file;

static bool main_load(const char *path, char *into, size_t capacity, core_str_t *text) {
    int64_t length = hwsys_reading.read_text(NULL, path, into, capacity);
    *text = (core_str_t){into, length < 0 ? 0u : (size_t)length};
    return length >= 0 && text->len < capacity;
}

static int main_judge(char **arguments, core_buf_t *rows) {
    core_str_t lines;
    core_str_t truths;
    bool good;
    if (!main_load(arguments[2], main_lines, sizeof main_lines, &lines) || !main_load(arguments[3], main_truths, sizeof main_truths, &truths)) {
        return MAIN_REFUSED;
    }
    good = hwjudge_all(lines, truths, &main_line, rows);
    return hwsys_running.write(NULL, core_buf_str(rows)) && good ? MAIN_GOOD : MAIN_BAD;
}

static bool main_in_folder(const char *folder) {
    core_buf_t path;
    (void)core_buf_init(&path, main_path, sizeof main_path);
    core_buf_put_str(&path, core_str_from_cstr(folder));
    core_buf_put_str(&path, core_str_from_cstr("/hwcheck.burn"));
    return !core_buf_overflow(&path);
}

static bool main_number(const char *text, uint64_t least, uint64_t most, uint64_t *number) {
    return core_parse_u64(core_str_from_cstr(text), number) && *number >= least && *number <= most;
}

static bool main_did(const hwburn *burn, hwtruth_kind kind, uint64_t amount, core_buf_t *row) {
    hwtruth truth;
    return (kind != HWTRUTH_DISK || hwsys_open_through(main_path, &main_file)) && hwburn_run(burn, kind, amount, &truth)
        && hwtruth_write(row, &truth) && hwsys_running.write(NULL, core_buf_str(row));
}

static int main_burn(int count, char **arguments, core_buf_t *row) {
    hwburn burn = {.ops = &hwsys_running, .ctx = &main_clock, .memory = main_memory, .memory_size = sizeof main_memory, .path = main_path,
                   .write = hwsys_write_through, .file = &main_file};
    hwtruth_kind kind = HWTRUTH_CPU;
    uint64_t amount = 0;
    uint64_t seconds = 0;
    if (!main_in_folder(count == MAIN_BURN_WORDS ? arguments[5] : ".") || !hwtruth_kind_read(core_str_from_cstr(arguments[2]), &kind)
        || !main_number(arguments[3], 1, kind == HWTRUTH_CPU ? HWBURN_CPU_MAX : HWBURN_MIB_MAX, &amount)
        || !main_number(arguments[4], MAIN_SECONDS_MIN, MAIN_SECONDS_MAX, &seconds)) {
        return MAIN_REFUSED;
    }
    burn.hold_ms = (int64_t)seconds * MAIN_SECOND_MS;
    if (main_did(&burn, kind, amount, row)) {
        return MAIN_GOOD;
    }
    (void)hwsys_running.complain(NULL, core_str_from_cstr("hwcheck: not done: a clock, or FOLDER has no room or a file hwcheck.burn\n"));
    return MAIN_BAD;
}

static const char main_usage[] = "usage: hwcheck burn cpu|memory|tmpfs|cache|disk AMOUNT SECONDS [FOLDER]\n"
                                 "       hwcheck judge LINES TRUTH\n"
                                 "AMOUNT: cpu 1 to 1000 thousandths of a thread, else 1 to 512 MiB, for disk a second; SECONDS: 3 to 600\n";

int main(int count, char **arguments) {
    core_buf_t rows;
    int code = MAIN_REFUSED;
    (void)core_buf_init(&rows, main_rows, sizeof main_rows);
    if (count == MAIN_JUDGE_WORDS && strcmp(arguments[1], "judge") == 0) {
        code = main_judge(arguments, &rows);
    } else if ((count == MAIN_BURN_WORDS || count == MAIN_BURN_WORDS - 1) && strcmp(arguments[1], "burn") == 0 && posix_clock_init_real(&main_clock)) {
        code = main_burn(count, arguments, &rows);
    }
    if (code == MAIN_REFUSED) {
        (void)hwsys_running.complain(NULL, core_str_from_cstr(main_usage));
    }
    return code;
}
