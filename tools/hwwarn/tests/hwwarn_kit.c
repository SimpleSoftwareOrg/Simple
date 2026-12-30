#include "tools/hwwarn/tests/hwwarn_kit.h"

#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwname.h"

enum {
    HWWARN_KIT_FILES = 64,
    HWWARN_KIT_BYTES = 9437184,
    HWWARN_KIT_CHUNK = 65536,
    HWWARN_KIT_SPAN_MS = 60000,
    HWWARN_KIT_SEEN = 60
};

const char *const hwwarn_kit_first_file = "hw1m-20270115T000000000.csv";
const char *const hwwarn_kit_usual_wear = "disk nvme0 1799999000 5 100 10 0\n";

hwwarn hwwarn_kit_warn;
char hwwarn_kit_look_text[HWWARN_LOOK_BYTES];

static simfs_t kit_simfs;
static _Alignas(16) uint8_t kit_storage[HWWARN_KIT_FILES * 256 + HWWARN_KIT_BYTES + 4096];
static char kit_chunk[HWWARN_KIT_CHUNK];
static char kit_current[PORTS_KFS_NAME_MAX + 1u];
static char kit_line_text[HWLINE_LONGEST];
static char kit_header_buf[HWLINE_LONGEST];
static core_buf_t kit_header_view;
static hwline kit_sample;

static void kit_require(bool holds) {
    if (!holds) abort();
}

static void kit_open(const char *wear_text) {
    kit_require(simfs_init(&kit_simfs, (simfs_storage){kit_storage, sizeof kit_storage}, HWWARN_KIT_FILES, HWWARN_KIT_BYTES));
    memset(&hwwarn_kit_warn, 0, sizeof hwwarn_kit_warn);
    hwwarn_kit_warn.folder = simfs_port(&kit_simfs);
    hwwarn_kit_warn.now_ms = HWWARN_KIT_NOW_MS;
    hwwarn_kit_warn.wear_text = core_str_from_cstr(wear_text);
    (void)core_buf_init(&kit_header_view, kit_header_buf, sizeof kit_header_buf);
    kit_require(hwline_write_header(&kit_header_view));
}

void hwwarn_kit_reset(const char *wear_text) {
    kit_open(wear_text);
    hwwarn_kit_set_file(hwwarn_kit_first_file);
    hwwarn_kit_header();
}

void hwwarn_kit_reset_plain(const char *wear_text) {
    kit_open(wear_text);
    kit_current[0] = '\0';
}

void hwwarn_kit_set_file(const char *name) {
    size_t length = strlen(name);
    kit_require(length <= PORTS_KFS_NAME_MAX);
    memcpy(kit_current, name, length + 1u);
}

void hwwarn_kit_raw_len(const char *text, size_t length) {
    kit_require(kit_current[0] != '\0');
    kit_require(simfs_append_sync(&kit_simfs, core_str_from_cstr(kit_current), text, length) == PORTS_KFS_OK);
}

void hwwarn_kit_raw(const char *text) {
    hwwarn_kit_raw_len(text, strlen(text));
}

void hwwarn_kit_put_file(const char *name, const char *text) {
    kit_require(simfs_append_sync(&kit_simfs, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK);
}

void hwwarn_kit_put_huge(void) {
    size_t left = HWWARN_FILE_BYTES + 1u;
    memset(kit_chunk, 'x', sizeof kit_chunk);
    while (left > 0u) {
        size_t step = left < sizeof kit_chunk ? left : sizeof kit_chunk;
        hwwarn_kit_raw_len(kit_chunk, step);
        left -= step;
    }
}

void hwwarn_kit_header(void) {
    core_str_t head = core_buf_str(&kit_header_view);
    hwwarn_kit_raw_len(head.ptr, head.len);
}

void hwwarn_kit_header_text(const char *text) {
    hwwarn_kit_raw(text);
}

core_str_t hwwarn_kit_header_str(void) {
    return core_buf_str(&kit_header_view);
}

static void kit_fill_base(hwline_fold fold, int64_t ago, const char *machine, int64_t free_kib) {
    size_t length = strlen(machine);
    kit_require(length <= HWLINE_MACHINE_MAX);
    memset(&kit_sample, 0, sizeof kit_sample);
    kit_sample.at_ms = (int64_t)HWWARN_KIT_NOW_MS - ago * HWWARN_KIT_MINUTE_MS;
    kit_sample.span_ms = HWWARN_KIT_SPAN_MS;
    kit_sample.seen = HWWARN_KIT_SEEN;
    kit_sample.fold = fold;
    kit_sample.machine_len = length & UINT8_MAX;
    memcpy(kit_sample.machine, machine, length);
    for (uint32_t place = 0; place < HWLINE_VALUES; place++) kit_sample.value[place] = HWLINE_UNKNOWN;
    kit_sample.value[HWLINE_CPU_HEAT] = HWWARN_KIT_CPU_HEAT;
    kit_sample.value[HWLINE_DISK0_HEAT] = HWWARN_KIT_DISK_HEAT;
    kit_sample.value[HWLINE_DISK0_SIZE_KIB] = HWWARN_KIT_DISK_SIZE_KIB;
    kit_sample.value[HWLINE_DISK0_FREE_KIB] = free_kib;
}

static void kit_append_sample(void) {
    core_buf_t into;
    core_str_t text;
    (void)core_buf_init(&into, kit_line_text, sizeof kit_line_text);
    kit_require(hwline_write(&into, &kit_sample));
    text = core_buf_str(&into);
    hwwarn_kit_raw_len(text.ptr, text.len);
}

core_str_t hwwarn_kit_line(hwline_fold fold, int64_t ago, const char *machine, int64_t free_kib) {
    core_buf_t into;
    kit_fill_base(fold, ago, machine, free_kib);
    (void)core_buf_init(&into, kit_line_text, sizeof kit_line_text);
    kit_require(hwline_write(&into, &kit_sample));
    return core_buf_str(&into);
}

void hwwarn_kit_minute_machine(int64_t ago, const char *machine, int64_t free_kib) {
    kit_fill_base(HWLINE_FOLD_MIN, ago, machine, 1);
    kit_append_sample();
    kit_fill_base(HWLINE_FOLD_MEAN, ago, machine, free_kib);
    kit_append_sample();
    kit_fill_base(HWLINE_FOLD_MAX, ago, machine, 1);
    kit_append_sample();
}

void hwwarn_kit_minute(int64_t ago, int64_t free_kib) {
    hwwarn_kit_minute_machine(ago, "barn", free_kib);
}

void hwwarn_kit_minute_heat(int64_t ago, int64_t cpu_heat, int64_t disk_heat) {
    kit_fill_base(HWLINE_FOLD_MIN, ago, "barn", 1);
    kit_append_sample();
    kit_fill_base(HWLINE_FOLD_MEAN, ago, "barn", HWWARN_KIT_CALM_FREE_KIB);
    kit_sample.value[HWLINE_CPU_HEAT] = cpu_heat;
    kit_sample.value[HWLINE_DISK0_HEAT] = disk_heat;
    kit_append_sample();
    kit_fill_base(HWLINE_FOLD_MAX, ago, "barn", 1);
    kit_append_sample();
}

void hwwarn_kit_series(int64_t first_ago, int64_t last_ago, int64_t free_kib) {
    for (int64_t ago = first_ago; ago >= last_ago; ago--) hwwarn_kit_minute(ago, free_kib);
}

void hwwarn_kit_falling(int64_t first_ago, int64_t last_ago, int64_t extra_kib) {
    for (int64_t ago = first_ago; ago >= last_ago; ago--) {
        int64_t free_kib = HWWARN_KIT_FALL_BASE_KIB + ago * HWWARN_KIT_FALL_STEP_KIB + extra_kib;
        hwwarn_kit_minute(ago, free_kib);
    }
}

void hwwarn_kit_die(void) {
    simfs_fault_t fault = {SIMFS_FAULT_DIE, 1};
    kit_require(simfs_fault(&kit_simfs, &fault));
    kit_require(simfs_append_sync(&kit_simfs, core_str_from_cstr(hwwarn_kit_first_file), "x", 1) == PORTS_KFS_E_IO);
}

hwwarn_code hwwarn_kit_run(core_buf_t *look) {
    (void)core_buf_init(look, hwwarn_kit_look_text, sizeof hwwarn_kit_look_text);
    return hwwarn_look(&hwwarn_kit_warn, look);
}

void hwwarn_kit_format_name(int64_t ago, char *into, size_t capacity) {
    core_buf_t view;
    int64_t at_ms = (int64_t)HWWARN_KIT_NOW_MS - ago * HWWARN_KIT_MINUTE_MS;
    (void)core_buf_init(&view, into, capacity);
    kit_require(hwname_write(&view, HWNAME_MINUTES, at_ms));
}
