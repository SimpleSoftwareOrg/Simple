#include "lib/drv/figurefile/tests/figurefilekit.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "lib/sim/simclock/simclock.h"
#include "lib/sim/testfit/testfit.h"

typedef struct kit_file {
    figurefile_mark mark;
    int64_t refusal;
    bool there;
    char text[FIGUREFILEKIT_TEXT];
} kit_file;

figurefile figurefilekit_files;
figurefilekit_taken figurefilekit_last;
const char *figurefilekit_while_read;
uint32_t figurefilekit_reads;
uint32_t figurefilekit_cut;

static const char *const kit_names[FIGUREFILE_FILES] = {"alpha", "bravo", "carol", "delta", "echo", "foxy", "golf", "hotel"};
static kit_file files[FIGUREFILE_FILES];
static figurefile_place places[FIGUREFILE_FILES];
static char addresses[FIGUREFILE_FILES][16];
static uint64_t next_number;
static simclock_t clock_now;

static kit_file *find(const char *address) {
    for (uint32_t file = 0; file < FIGUREFILE_FILES; file++) {
        if (strcmp(addresses[file], address) == 0) return &files[file];
    }
    return NULL;
}

static void put_text(kit_file *file, const char *text) {
    ports_wall_time_t now = {0};
    testfit_sure(simclock_wall_now(&clock_now, &now) == PORTS_WALL_OK);
    (void)snprintf(file->text, sizeof file->text, "%s", text);
    file->there = true;
    file->refusal = 0;
    file->mark.size = strlen(file->text);
    file->mark.changed_s = now.sec;
    file->mark.changed_ns = now.ms * INT64_C(1000000);
    file->mark.plain = true;
}

static int64_t kit_see(void *context, const char *address, figurefile_mark *mark) {
    const kit_file *file = find(address);
    if (context != files || file == NULL || !file->there) return -ENOENT;
    *mark = file->mark;
    return 0;
}

static int64_t kit_read(void *context, const char *address, figurefile_reading *reading) {
    kit_file *file = find(address);
    size_t length;
    figurefilekit_reads++;
    if (context != files || file == NULL || !file->there) return -ENOENT;
    if (file->refusal != 0) return file->refusal;
    length = strlen(file->text) - figurefilekit_cut;
    figurefilekit_cut = 0;
    reading->length = length < reading->capacity ? length : reading->capacity;
    memcpy(reading->bytes, file->text, reading->length);
    if (figurefilekit_while_read != NULL) {
        put_text(file, figurefilekit_while_read);
        file->mark.changed_ns++;
        figurefilekit_while_read = NULL;
    }
    reading->mark = file->mark;
    return 0;
}

static const figurefile_sys kit_sys = {.see = kit_see, .read = kit_read};

static void kit_take(void *context, const figurefile_table *table) {
    core_str_t first = figurefile_cell(table, 0, 0);
    figurefilekit_taken *last = context;
    last->count++;
    last->file = table->file;
    last->rows = table->rows;
    last->columns = table->columns;
    last->written_ms = table->written_ms;
    memset(last->first, 0, sizeof last->first);
    if (first.len > 0 && first.len < sizeof last->first) memcpy(last->first, first.ptr, first.len);
}

static const figurefile_take_ops kit_take_ops = {kit_take};

void figurefilekit_reset(void) {
    memset(files, 0, sizeof files);
    memset(&figurefilekit_last, 0, sizeof figurefilekit_last);
    figurefilekit_while_read = NULL;
    figurefilekit_reads = 0;
    figurefilekit_cut = 0;
    next_number = 100;
    simclock_init(&clock_now, 1000);
    simclock_wall_set(&clock_now, FIGUREFILEKIT_WALL_S, 0);
}

figurefile_config figurefilekit_config(uint32_t count) {
    for (uint32_t file = 0; file < FIGUREFILE_FILES; file++) {
        (void)snprintf(addresses[file], sizeof addresses[file], "/kit/%s", kit_names[file]);
        places[file] = (figurefile_place){core_str_from_cstr(kit_names[file]), core_str_from_cstr(addresses[file])};
    }
    return (figurefile_config){.sys = &kit_sys, .sys_context = files, .mono = simclock_port(&clock_now), .wall = simclock_wall_port(&clock_now),
                               .places = places, .count = count, .take = &kit_take_ops, .take_context = &figurefilekit_last};
}

bool figurefilekit_begin(uint32_t count) {
    figurefile_config config;
    figurefilekit_reset();
    config = figurefilekit_config(count);
    return figurefile_init(&figurefilekit_files, &config);
}

void figurefilekit_move(uint32_t file, const char *text) {
    files[file].mark.number = next_number;
    next_number++;
    put_text(&files[file], text);
}

void figurefilekit_write(uint32_t file, const char *text) {
    put_text(&files[file], text);
}

void figurefilekit_remove(uint32_t file) {
    files[file].there = false;
}

void figurefilekit_put_back(uint32_t file) {
    files[file].there = true;
}

void figurefilekit_link(uint32_t file) {
    figurefilekit_move(file, "name\nsomewhere\n");
    files[file].mark.plain = false;
}

void figurefilekit_refuse_read(uint32_t file, int64_t refusal) {
    files[file].refusal = refusal;
}

void figurefilekit_pass(uint64_t milliseconds) {
    simclock_advance(&clock_now, milliseconds);
}

void figurefilekit_wall_set(int64_t seconds) {
    simclock_wall_set(&clock_now, seconds, 0);
}

void figurefilekit_looks(uint32_t count) {
    for (uint32_t look = 0; look < count; look++) {
        figurefile_turn(&figurefilekit_files);
        figurefilekit_pass(FIGUREFILE_LOOK_MS);
    }
}

figurefile_report figurefilekit_report(uint32_t file) {
    return figurefile_report_of(&figurefilekit_files, file);
}
