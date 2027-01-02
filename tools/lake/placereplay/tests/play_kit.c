#include "tools/lake/placereplay/tests/play_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simrng/simrng.h"

enum { DAY_JOBS = 200, KINDS = 20, TEXT_BYTES = 524288, NO_QUEUE_MS = 100 };

static const char machine_text[] = "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
                                   "north\t10000\t1000\t4000000\t9000000\t\t\t60\n"
                                   "east\t24000\t700\t6000000\t9000000\t\t\t60\n"
                                   "west\t16000\t800\t6000000\t9000000\t\t\t60\n";
static const char class_text[] =
    "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n"
    "build\t60000\t240000\t1000000\t500000\t\t\t\t2000000\t1000000\n"
    "test\t20000\t40000\t300000\t10000\t\t\t\t600000\t20000\n";
static const char job_head[] =
    "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n";

static placereplay_machines g_machines;
static placereplay_classes g_classes;
static placereplay_jobs g_jobs;
static placereplay_input g_input;
static placereplay g_work;
static char g_text[TEXT_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static core_buf_t job_file(void) {
    core_buf_t text;
    require(core_buf_init(&text, g_text, sizeof g_text));
    core_buf_put_str(&text, core_str_from_cstr(job_head));
    return text;
}

static placereplay_input *read_input(const core_buf_t *jobs) {
    placereplay_places places = {&g_machines, &g_classes};
    require(!core_buf_overflow(jobs));
    require(placereplay_read_machines(core_str_from_cstr(machine_text), &g_machines) == 0);
    require(placereplay_read_classes(core_str_from_cstr(class_text), &g_classes) == 0);
    require(placereplay_read_jobs(core_buf_str(jobs), &places, &g_jobs) == 0);
    return &g_input;
}

placereplay_input *kit_play_input(const char *job_rows, uint32_t copies, uint32_t seeds) {
    core_buf_t text = job_file();
    g_input = (placereplay_input){&g_machines, &g_classes, &g_jobs, copies, seeds};
    core_buf_put_str(&text, core_str_from_cstr(job_rows));
    return read_input(&text);
}

static void put_field(core_buf_t *text, uint64_t number) {
    core_buf_put_char(text, '\t');
    core_buf_put_u64(text, number);
}

static void put_invented_job(core_buf_t *text, simrng_t *random, uint64_t asked_ms) {
    static const char *const machines[] = {"\tnorth", "\teast", "\twest"};
    static const char *const ends[] = {"\texit", "\texit", "\texit", "\texit", "\texit", "\texit", "\texit", "\texit", "\tmemory", "\twall"};
    uint64_t kind = 1u + simrng_below(random, KINDS);
    uint64_t run_ms = kind * 3000u + simrng_below(random, 20000);
    core_buf_put_u64(text, asked_ms);
    put_field(text, kind);
    core_buf_put_str(text, core_str_from_cstr(kind % 2u == 0 ? "\tbuild" : "\ttest"));
    core_buf_put_str(text, core_str_from_cstr(machines[simrng_below(random, 3)]));
    core_buf_put_str(text, core_str_from_cstr(ends[simrng_below(random, 10)]));
    put_field(text, run_ms);
    put_field(text, run_ms * (1u + kind % 5u));
    put_field(text, kind * 100000u + simrng_below(random, kind * 40000u));
    core_buf_put_str(text, core_str_from_cstr("\t\t\t\t\n"));
}

placereplay_input *kit_invented_day(uint32_t copies, uint32_t seeds) {
    core_buf_t text = job_file();
    simrng_t random;
    uint64_t asked_ms = 1000;
    simrng_seed(&random, 5);
    g_input = (placereplay_input){&g_machines, &g_classes, &g_jobs, copies, seeds};
    for (uint32_t index = 0; index < DAY_JOBS; index++) {
        put_invented_job(&text, &random, asked_ms);
        asked_ms += simrng_below(&random, 9000);
    }
    return read_input(&text);
}

placereplay_input *kit_many_kinds(uint32_t kinds) {
    core_buf_t text = job_file();
    g_input = (placereplay_input){&g_machines, &g_classes, &g_jobs, 1, 1};
    for (uint32_t kind = KIT_KIND_IN_USE + 1u; kind <= kinds; kind++) {
        core_buf_put_u64(&text, kind * NO_QUEUE_MS);
        put_field(&text, kind % KIT_KIND_EVERY == 0 ? KIT_KIND_IN_USE : kind);
        core_buf_put_str(&text, core_str_from_cstr("\ttest\tnorth\texit\t1\t1\t\t\t\t\t\n"));
    }
    return read_input(&text);
}

placereplay *kit_work(void) {
    return &g_work;
}

static bool collect(void *context, const char *text, size_t length) {
    kit_written *written = context;
    if (length >= written->limit - written->length) return false;
    memcpy(written->text + written->length, text, length);
    written->length += length;
    written->text[written->length] = '\0';
    return true;
}

placereplay_out kit_out(kit_written *written) {
    written->length = 0;
    written->text[0] = '\0';
    written->limit = sizeof written->text;
    return (placereplay_out){written, collect};
}
