#include "tools/lake/placereplay/tests/read_kit.h"

#include <stdlib.h>

#include "lib/base/core/buf.h"

enum { TEXT_BYTES = 65536 };

static char g_text[TEXT_BYTES];

const char *kit_head(kit_file file) {
    static const char *const heads[] = {
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n",
        "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n",
        "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"};
    return heads[file];
}

static core_str_t joined(kit_file file, const char *first, const char *second) {
    core_buf_t text;
    kit_require(core_buf_init(&text, g_text, sizeof g_text));
    core_buf_put_str(&text, core_str_from_cstr(kit_head(file)));
    core_buf_put_str(&text, core_str_from_cstr(first));
    core_buf_put_str(&text, core_str_from_cstr(second));
    kit_require(!core_buf_overflow(&text));
    return core_buf_str(&text);
}

uint32_t kit_machines(const char *first, const char *second, placereplay_machines *machines) {
    return placereplay_read_machines(joined(KIT_MACHINES, first, second), machines);
}

uint32_t kit_classes(const char *first, const char *second, placereplay_classes *classes) {
    return placereplay_read_classes(joined(KIT_CLASSES, first, second), classes);
}

uint32_t kit_jobs_of(core_str_t text, placereplay_jobs *jobs) {
    static const placereplay_machines machines = {.count = 2, .rows = {{.name = {"north", 5}}, {.name = {"south", 5}}}};
    static const placereplay_classes classes = {.count = 2, .rows = {{.name = {"build", 5}}, {.name = {"test", 4}}}};
    placereplay_places places = {&machines, &classes};
    return placereplay_read_jobs(text, &places, jobs);
}

uint32_t kit_jobs(const char *first, const char *second, placereplay_jobs *jobs) {
    return kit_jobs_of(joined(KIT_JOBS, first, second), jobs);
}

core_str_t kit_fuzz_text(kit_file file, const uint8_t *data, size_t size) {
    static const char *const words[] = {"\t",   "\t",   "\t",    "\t\t\t", "\n",   "0",    "1",      "7",
                                        "10",   "4294967294", "north", "south",  "build", "test", "exit",   "wall",
                                        "memory", "disk", "north\t9\t9\t9\t9\t\t\t0\n", "build\t\t\t9\t9\t\t\t\t9\t9\n",
                                        "5\t\ttest\tsouth\tdisk\t1\t2\t3\t4\t5\t6\t7\n"};
    enum { WORDS = sizeof words / sizeof words[0] };
    core_buf_t text;
    kit_require(core_buf_init(&text, g_text, sizeof g_text));
    core_buf_put_str(&text, core_str_from_cstr(kit_head(file)));
    for (size_t index = 0; index < size; index++) {
        if (data[index] < WORDS) core_buf_put_str(&text, core_str_from_cstr(words[data[index]]));
        if (data[index] >= WORDS) core_buf_put_char(&text, (char)data[index]);
    }
    return core_buf_str(&text);
}

void kit_require(bool holds) {
    if (!holds) abort();
}
