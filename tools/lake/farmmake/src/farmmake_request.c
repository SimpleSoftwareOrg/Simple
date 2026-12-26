#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "tools/lake/farmmake/src/farmmake_internal.h"

enum { NAMED_ARGUMENTS = 3, FIRST_COUNT = 3, FILES = 3, COUNTS_MOST = 3, TWENTY = 20 };

typedef struct request_command {
    const char *name;
    int least;
    int most;
} request_command;

static const request_command commands[FILES] = {{"machines", 4, 4}, {"classes", 4, 4}, {"day", 5, 6}};

static bool is_count(uint32_t number, uint32_t most) {
    return number >= 1 && number <= most;
}

bool farmmake_is_allowed(const farmmake_request *request) {
    if (request->file == FARMMAKE_MACHINE_FILE) return is_count(request->machines, FARMMAKE_MACHINES);
    if (request->file != FARMMAKE_CLASS_FILE && request->file != FARMMAKE_JOB_FILE) return false;
    if (!is_count(request->classes, FARMMAKE_CLASSES)) return false;
    return request->file == FARMMAKE_CLASS_FILE || (is_count(request->jobs, FARMMAKE_JOBS) && request->left_out_percent <= 100);
}

bool farmmake_write(farmmake *work, const farmmake_request *request, const farmmake_out *out) {
    if (!farmmake_is_allowed(request)) return false;
    work->out = out;
    if (request->file == FARMMAKE_MACHINE_FILE) return farmmake_write_machines(work, request);
    if (request->file == FARMMAKE_CLASS_FILE) return farmmake_write_classes(work, request);
    return farmmake_write_day(work, request);
}

static bool is_word(const char *argument, const char *word) {
    return core_str_eq(core_str_from_cstr(argument), core_str_from_cstr(word));
}

static bool count_of(const char *argument, uint32_t *number) {
    uint64_t parsed = 0;
    if (!core_parse_u64(core_str_from_cstr(argument), &parsed) || parsed > UINT32_MAX) return false;
    *number = parsed & UINT32_MAX;
    return true;
}

static bool counts_of(int count, char *const *arguments, farmmake_request *request) {
    uint32_t *const places[FILES][COUNTS_MOST] = {
        {&request->machines}, {&request->classes}, {&request->jobs, &request->classes, &request->left_out_percent}};
    for (int index = FIRST_COUNT; index < count; index++) {
        if (!count_of(arguments[index], places[request->file][index - FIRST_COUNT])) return false;
    }
    return true;
}

static uint32_t command_named(const char *name) {
    uint32_t file = 0;
    while (file < FILES && !is_word(name, commands[file].name)) file++;
    return file;
}

bool farmmake_request_of(int count, char *const *arguments, farmmake_request *request) {
    uint32_t file;
    *request = (farmmake_request){.seed = TWENTY, .machines = TWENTY};
    if (count < NAMED_ARGUMENTS) return false;
    if (count == NAMED_ARGUMENTS) return is_word(arguments[1], "machines") && is_word(arguments[2], "twenty");
    file = command_named(arguments[1]);
    if (file == FILES || count < commands[file].least || count > commands[file].most) return false;
    *request = (farmmake_request){.file = (farmmake_file)file};
    return core_parse_u64(core_str_from_cstr(arguments[2]), &request->seed) && counts_of(count, arguments, request) && farmmake_is_allowed(request);
}
