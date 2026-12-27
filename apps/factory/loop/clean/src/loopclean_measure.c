#include "apps/factory/loop/clean/loopclean.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPCLEAN_MEASURE_SECONDS = 60 };

static void loopclean_add_folder(loopclean *clean, core_str_t runs, const char *between, int64_t run) {
    core_buf_t folder;
    (void)core_buf_init(&folder, clean->place, sizeof clean->place);
    core_buf_put_str(&folder, runs);
    looptext_put(&folder, between);
    core_buf_put_u64(&folder, (uint64_t)run);
    loopcommand_add(&clean->command, core_buf_str(&folder));
}

uint64_t loopclean_measure(loopclean *clean, core_str_t runs, int64_t run) {
    core_str_t line;
    core_str_t out;
    uint64_t bytes = 0;
    uint64_t all = 0;
    if (runs.len == 0) return 0;
    loopcommand_begin(&clean->command, core_str_from_cstr("du"), LOOPCLEAN_MEASURE_SECONDS);
    loopcommand_add_words(&clean->command, "-s -x -B1 --");
    loopclean_add_folder(clean, runs, "/", run);
    loopclean_add_folder(clean, runs, "/../cache/", run);
    if (!loopcommand_run(clean->world, &clean->command, &clean->answer)) return 0;
    out = clean->answer.out;
    while (looptext_line(&out, &line)) {
        if (looptext_take_number(&line, &bytes)) all += bytes;
    }
    return all;
}
