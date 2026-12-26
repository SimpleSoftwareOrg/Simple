#include "tools/lake/farmmake/tests/farmmake_kit.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { SLOTS = 2, SMALL_BYTES = 8192, DAY_BYTES = 5000000, SOILED = 0xA5 };

typedef struct kit_text {
    char *bytes;
    size_t length;
    size_t limit;
} kit_text;

static farmmake g_work;
static char g_texts[SLOTS][DAY_BYTES];
static char g_machine_texts[SLOTS][SMALL_BYTES];
static char g_class_texts[SLOTS][SMALL_BYTES];
static char g_day_texts[SLOTS][DAY_BYTES];
static farmmake_kit_files g_files[SLOTS];
static char g_digest[2 * SHA256_BYTES + 1];

void farmmake_kit_require(bool holds) {
    if (!holds) abort();
}

void farmmake_kit_soil(void) {
    memset(&g_work, SOILED, sizeof g_work);
}

farmmake_request farmmake_kit_machines(uint64_t seed, uint32_t machines) {
    return (farmmake_request){.seed = seed, .file = FARMMAKE_MACHINE_FILE, .machines = machines};
}

farmmake_request farmmake_kit_classes(uint64_t seed, uint32_t classes) {
    return (farmmake_request){.seed = seed, .file = FARMMAKE_CLASS_FILE, .classes = classes};
}

farmmake_request farmmake_kit_day(uint64_t seed, uint32_t jobs, uint32_t classes, uint32_t left_out) {
    return (farmmake_request){.seed = seed, .file = FARMMAKE_JOB_FILE, .classes = classes, .jobs = jobs, .left_out_percent = left_out};
}

static bool collect(void *context, const char *text, size_t length) {
    kit_text *into = context;
    if (length > into->limit - into->length) return false;
    memcpy(into->bytes + into->length, text, length);
    into->length += length;
    return true;
}

static core_str_t written(const farmmake_request *request, char *bytes, size_t limit) {
    kit_text into = {bytes, 0, limit};
    farmmake_out out = {&into, collect};
    if (!farmmake_write(&g_work, request, &out)) return (core_str_t){bytes, 0};
    return (core_str_t){bytes, into.length};
}

core_str_t farmmake_kit_text(uint32_t slot, const farmmake_request *request) {
    return written(request, g_texts[slot], sizeof g_texts[slot]);
}

const farmmake_kit_files *farmmake_kit_read(uint32_t slot, const farmmake_request *day, uint32_t machines) {
    farmmake_kit_files *files = &g_files[slot];
    placereplay_places places = {&files->machines, &files->classes};
    farmmake_request machine_file = farmmake_kit_machines(day->seed, machines);
    farmmake_request class_file = farmmake_kit_classes(day->seed, day->classes);
    core_str_t machine_text = written(&machine_file, g_machine_texts[slot], sizeof g_machine_texts[slot]);
    core_str_t class_text = written(&class_file, g_class_texts[slot], sizeof g_class_texts[slot]);
    core_str_t day_text = written(day, g_day_texts[slot], sizeof g_day_texts[slot]);
    if (placereplay_read_machines(machine_text, &files->machines) != 0) return NULL;
    if (placereplay_read_classes(class_text, &files->classes) != 0) return NULL;
    return placereplay_read_jobs(day_text, &places, &files->jobs) == 0 ? files : NULL;
}

const char *farmmake_kit_digest(core_str_t text) {
    static const char letters[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES];
    farmmake_kit_require(sha256_of(text.ptr, text.len, digest));
    for (uint32_t index = 0; index < SHA256_BYTES; index++) {
        g_digest[2u * index] = letters[digest[index] >> 4u];
        g_digest[2u * index + 1u] = letters[digest[index] & 15u];
    }
    return g_digest;
}
